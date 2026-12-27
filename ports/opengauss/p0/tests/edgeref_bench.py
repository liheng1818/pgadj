"""Quick paired GraphCRUD EU benchmark for openGauss EdgeRef P4-0 / P4-4."""
import argparse
from collections import Counter
from contextlib import contextmanager
import hashlib
import json
import math
import multiprocessing as mp
import os
import random
import time
from multiprocessing.connection import wait
from pathlib import Path

from bench import WAIT_SQL, lsn
from p40 import CASES, TABLES, Session, graph, profile, require
from p40_movers import VALUE

CLOCK = time.monotonic_ns
SECOND = 10**9
DEGREE = 50


def check_server(db, expected):
    require(profile(db) == 'B', 'install install_edgeref.sql in a fresh PG-mode database')
    tag = int(db.one("SELECT pgadj_p0.edge_ref('(0,1)'::tid)"))
    actual = 'p40' if tag >> 48 == 4 else 'p44' if tag >> 54 == 5 else 'unknown'
    require(actual == expected, f'expected {expected}, server has {actual}')
    require(db.one('SHOW transaction_isolation') == 'read committed', 'need READ COMMITTED')


def fixture(n):
    # Both populations have identical in/out degree. No loops or parallel pairs.
    return {(s, 1+(s-1+d) % n): (d % 2 == 1)
            for s in range(1, n+1) for d in range(1, DEGREE+1)}


def initial(db, n):
    """One atomic bulk fixture, never import into an existing graph."""
    db.query('BEGIN')
    try:
        db.query('LOCK TABLE ' + ','.join('pgadj_p0.'+t for t in TABLES) +
                 ' IN ACCESS EXCLUSIVE MODE')
        db.check_empty()
        db.nodes(n)
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        db.query(f"""
            INSERT INTO pgadj_p0.edge(src,dst,rel_type,ts,payload)
            SELECT a.x1ref,b.x1ref,7,0,CASE WHEN k%2=1 THEN '{VALUE}'::text END
            FROM pgadj_p0.person a CROSS JOIN generate_series(1,{DEGREE}) k
            JOIN pgadj_p0.person b ON b.kid=1+((a.kid-1+k)%{n})
            ORDER BY a.kid,k""")
        # Build both signed arcs from the actual TIDs using the installed version's
        # bulk Dense constructors. Never recompute a v2 route after initial import.
        db.query("""
            DO $seed$
            DECLARE
                r record;
                root_id bigint;
                actual tid;
            BEGIN
                FOR r IN
                    SELECT x, array_agg(CASE WHEN i=1 THEN pgadj_p0.pack_peer(peer,7)
                                             ELSE h END ORDER BY peer,h,i) AS pairs
                    FROM (SELECT src AS x,dst AS peer,pgadj_p0.edge_ref(ctid) AS h
                          FROM pgadj_p0.edge
                          UNION ALL SELECT dst,src,-pgadj_p0.edge_ref(ctid)
                          FROM pgadj_p0.edge) arcs CROSS JOIN generate_series(1,2) i
                    GROUP BY x ORDER BY x
                LOOP
                    root_id := pgadj_p0.build_directory(r.x,pgadj_p0.type_entries(r.x,7,r.pairs));
                    UPDATE pgadj_p0.x1 SET dense_root=root_id
                        WHERE ctid=pgadj_p0.pos(r.x) AND dense_root=0 RETURNING ctid INTO actual;
                    IF NOT FOUND OR actual<>pgadj_p0.pos(r.x) THEN
                        RAISE EXCEPTION 'missing or moved X1';
                    END IF;
                END LOOP;
            END;
            $seed$""")
        graph(db)
        db.query('COMMIT')
    except BaseException:
        db.query('ROLLBACK')
        raise
    for table in TABLES:
        db.query('ANALYZE pgadj_p0.' + table)


def snapshot(db, model, wide, full=False):
    """Check the entire business-key model and return physical locations."""
    rows = db.query('SELECT s.kid,t.kid,e.ts,e.ctid,e.payload IS NOT NULL '
                    'FROM pgadj_p0.edge e JOIN pgadj_p0.person s ON e.src=s.x1ref '
                    'JOIN pgadj_p0.person t ON e.dst=t.x1ref WHERE e.rel_type=7')
    positions = {}
    for s, t, ts, tid, has_payload in rows:
        key = int(s), int(t)
        require(key in model and key not in positions and ts == str(model[key]) and
                (has_payload == 't') == wide[key], f'wrong or duplicate edge {key} ts={ts}')
        positions[key] = tid
    require(len(positions) == len(model) == int(db.one('SELECT count(*) FROM pgadj_p0.edge')),
            'missing or extra edge')
    if full:
        require(db.one("SELECT count(*) FROM pgadj_p0.edge WHERE payload IS NOT NULL "
                       f"AND payload<>'{VALUE}'") == '0', 'external value changed')
        graph(db)
    return positions


def schedule(wide, clients, ratio, count, warmup, seed):
    """Return distinct warm and measured pairs, with balanced costs per client."""
    rng = random.Random(seed)
    pools = [[key for key in wide if wide[key] == kind] for kind in (False, True)]
    for pool in pools:
        rng.shuffle(pool)

    def split(size):
        moves = (size*ratio+50)//100
        groups = [[] for _ in range(clients)]
        # The remainder of the wide requests goes to clients with an extra op.
        for i in range(size):
            groups[i % clients].append(pools[int(i < moves)].pop())
        for group in groups:
            rng.shuffle(group)
        return groups

    measured = split(count)
    return list(zip(split(warmup), measured))


def update(db, pairs, value, deadline):
    times = []
    for s, t in pairs:
        start = CLOCK()
        require(start < deadline, 'window time limit reached, reduce request count')
        result = db.op('EU', s=s, t=t, v=value)
        stop = CLOCK()
        require(result == [value], f'EU {s}->{t}: {result} != {[value]}')
        times.append(stop-start)
    return times


def worker(pipe, limit):
    try:
        with Session() as db:
            db.query("SET application_name='pgadj_p0_worker'")
            db.query(f'SET statement_timeout={limit*1000}')
            while True:
                task = pipe.recv()
                if task is None:
                    return
                (warm, measured), value = task
                update(db, warm, -value, CLOCK()+limit*SECOND)
                pipe.send({'ready': True})
                start, deadline = pipe.recv()
                time.sleep(max(0, (start-CLOCK())/SECOND))
                began = CLOCK()
                times = update(db, measured, value, deadline)
                pipe.send({'end': CLOCK(), 'late': began-start, 'latencies': times})
    except (EOFError, BrokenPipeError):
        pass
    except Exception as exc:
        pipe.send({'error': str(exc)})
    finally:
        pipe.close()


@contextmanager
def connections(clients, limit):
    # Spawn so no client ever inherits the monitor's libpq connection.
    ctx = mp.get_context('spawn')
    workers = []
    try:
        for _ in range(clients):
            parent, child = ctx.Pipe()
            proc = ctx.Process(target=worker, args=(child, limit), daemon=True)
            proc.start()
            child.close()
            workers.append((parent, proc))
        yield [pipe for pipe, _ in workers]
        for pipe, _ in workers:
            pipe.send(None)
    finally:
        deadline = CLOCK()+2*SECOND
        for pipe, proc in workers:
            pipe.close()
            proc.join(max(0, (deadline-CLOCK())/SECOND))
            if proc.is_alive():
                proc.terminate()
                proc.join()


def collect(pipes, deadline, db=None, sample_ms=0):
    pending = set(pipes)
    replies = []
    waits = Counter()
    samples = 0
    next_sample = CLOCK()+sample_ms*10**6
    while pending:
        now = CLOCK()
        require(now < deadline, 'client or benchmark timeout')
        if sample_ms and now >= next_sample:
            for status, event, number in db.query(WAIT_SQL):
                # Some status strings end in a different transaction ID on every poll.
                waits[status.split(':')[0]+'/'+event] += int(number)
            samples += 1
            next_sample = CLOCK()+sample_ms*10**6
        wake = min(deadline, next_sample) if sample_ms else deadline
        for pipe in wait(pending, max(0, (wake-CLOCK())/SECOND)):
            msg = pipe.recv()
            require('error' not in msg, msg.get('error'))
            replies.append(msg)
            pending.remove(pipe)
    return replies, samples, dict(waits)


def measure(db, pipes, tasks, value, args, budget):
    for pipe, task in zip(pipes, tasks):
        pipe.send((task, value))
    collect(pipes, min(budget, CLOCK()+(args.window_seconds+30)*SECOND))
    before = lsn(db)
    start = CLOCK()+50_000_000
    deadline = min(budget, start+args.window_seconds*SECOND)
    for pipe in pipes:
        pipe.send((start, deadline))
    parts, samples, waits = collect(pipes, deadline+SECOND, db, args.sample_ms)
    wal = lsn(db)-before
    finish = max(p['end'] for p in parts)
    require(finish <= deadline, 'window over time limit, reduce --count / --single-count')
    elapsed = (finish-start)/SECOND
    times = sorted(t for p in parts for t in p['latencies'])
    n = len(times)
    require(n == sum(len(measured) for _, measured in tasks), 'short window')
    return dict(count=n, seconds=round(elapsed,6), tps=round(n/elapsed,2),
                avg_ms=round(sum(times)/n/1e6,3), max_ms=round(times[-1]/1e6,3),
                **{f'p{p}_ms': round(times[math.ceil(n*p/100)-1]/1e6,3) for p in (50,95,99)},
                start_skew_ms=round(max(p['late'] for p in parts)/1e6,3),
                wal_bytes=wal, wal_per_update=round(wal/n,1),
                wait_samples=samples, wait_counts=waits, errors=0, retries=0)


def verify(db, tasks, value, wide, model, before, ratio):
    measured = set()
    warmed = set()
    for warm, timed in tasks:
        for k in warm:
            warmed.add(k)
            model[k] = -value
        for k in timed:
            model[k] = value
            measured.add(k)
    require(len(measured | warmed) == sum(len(w)+len(t) for w,t in tasks), 'repeated pair')
    after = snapshot(db, model, wide, full=True)
    require(all(after[k] == before[k] for k in before.keys()-measured-warmed),
            'untouched edge moved')
    moved = {k for k in measured if before[k] != after[k]}
    expected = {k for k in measured if wide[k]}
    cross = sum(before[k].split(',')[0] != after[k].split(',')[0] for k in moved)
    stats = dict(moved=len(moved), cross_page=cross, actual_pct=100*len(moved)/len(measured),
                 unexpected_moves=len(moved-expected), missed_moves=len(expected-moved))
    require(moved == expected and len(moved)*100 == ratio*len(measured),
            f'movement mismatch for {ratio}%: {stats}')
    return after, stats


def request_count(args, clients):
    return args.single_count if clients == 1 and args.single_count else args.count


def validate(args):
    require(args.vertices > DEGREE, f'need more than {DEGREE} vertices')
    require(args.window_seconds > 0 and args.budget > 0 and args.sample_ms >= 0, 'invalid time limit')
    require(args.count > 0 and args.single_count >= 0, 'invalid count')
    require(len(set(args.clients)) == len(args.clients) and min(args.clients) >= 1,
            'use unique positive client counts')
    require(len(set(args.ratios)) == len(args.ratios) and 0 <= min(args.ratios)
            and max(args.ratios) <= 100, 'use unique integer percentages 0..100')
    for clients in args.clients:
        size = request_count(args, clients)
        require(size >= clients and args.warmup >= clients, 'need at least one warm and timed EU per client')
        for ratio in args.ratios:
            require(size*ratio % 100 == 0, 'count must allow exact ratios, try multiples of 100')
            moves = (size*ratio)//100 + (args.warmup*ratio+50)//100
            require(max(moves, size+args.warmup-moves) <= args.vertices*DEGREE//2,
                    'increase --vertices to give every request a distinct edge')


def run(args, emit):
    started = CLOCK()
    budget = started + args.budget*SECOND
    with Session() as db:
        check_server(db, args.expect)
        config = {k: v for k,v in vars(args).items() if k not in ('out', 'expect', 'compare')}
        config.update(degree=DEGREE, cypher=CASES['EU'], server=db.one('SELECT version()'),
                      sync=db.one('SHOW synchronous_commit'), fsync=db.one('SHOW fsync'))
        emit(kind='header', build=args.expect, config=config)
        wide = fixture(args.vertices)
        initial(db, args.vertices)
        model = dict.fromkeys(wide, 0)
        pos = snapshot(db, model, wide)
        emit(kind='ready', edges=len(pos), setup_seconds=round((CLOCK()-started)/SECOND,3))
        value = 0
        for clients in args.clients:
            require(CLOCK() < budget, 'benchmark budget exhausted')
            with connections(clients, args.window_seconds) as pipes:
                for ratio in args.ratios:
                    require(CLOCK() < budget, 'benchmark budget exhausted')
                    value += 1
                    tasks = schedule(wide, clients, ratio, request_count(args, clients),
                                     args.warmup, args.seed)
                    digest = hashlib.sha256(json.dumps(tasks).encode()).hexdigest()
                    try:
                        metrics = measure(db, pipes, tasks, value, args, budget)
                        pos, movement = verify(db, tasks, value, wide, model, pos, ratio)
                    except Exception as exc:
                        raise RuntimeError(f'clients={clients}, target={ratio}%: {exc}') from exc
                    emit(kind='window', clients=clients, target_pct=ratio,
                         workload=digest, **metrics, **movement)
        require(CLOCK() <= budget, 'benchmark budget exhausted during validation')
        emit(kind='done', result='PASS', windows=value, seconds=round((CLOCK()-started)/SECOND,3))


def results(path, build):
    data = [json.loads(line) for line in Path(path).read_text().splitlines()]
    require(data and data[0]['kind'] == 'header' and data[0]['build'] == build, f'expected {build}')
    require(data[-1].get('result') == 'PASS', f'incomplete run: {path}')
    cfg = data[0]['config']
    rows = [d for d in data if d['kind'] == 'window']
    require([(d['clients'],d['target_pct']) for d in rows] ==
            [(c,r) for c in cfg['clients'] for r in cfg['ratios']], 'missing or reordered windows')
    for d in rows:
        n = (cfg['single_count'] if d['clients'] == 1 else 0) or cfg['count']
        require(d['count'] == n and d['moved']*100 == d['target_pct']*n and
                d['unexpected_moves'] == d['missed_moves'] == d['errors'] == d['retries'] == 0,
                'invalid result')
    return cfg, rows


def compare(paths):
    old_cfg, old = results(paths[0], 'p40')
    new_cfg, new = results(paths[1], 'p44')
    require(old_cfg == new_cfg, 'different configurations')
    require(all(a['workload'] == b['workload'] for a,b in zip(old,new)), 'different requests')
    print('clients,pct,updates,old_tps,new_tps,speedup,old_p99_ms,new_p99_ms,'
          'old_wal_B_per_op,new_wal_B_per_op,old_cross_page,new_cross_page')
    for a,b in zip(old,new):
        print(a['clients'], a['target_pct'], a['count'], a['tps'], b['tps'],
              round(b['tps']/a['tps'],3), a['p99_ms'], b['p99_ms'],
              a['wal_per_update'], b['wal_per_update'], a['cross_page'], b['cross_page'], sep=',')


def integers(value):
    return [int(x) for x in value.split(',')]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--expect', choices=['p40','p44'], help='check installed EdgeRef format')
    p.add_argument('--out', help='create a new JSONL file')
    p.add_argument('--compare', nargs=2, metavar=('OLD','NEW'), help='print paired CSV offline')
    p.add_argument('--clients', type=integers, default='1,32,96')
    p.add_argument('--ratios', type=integers, default='0,1,10,50,100')
    p.add_argument('--vertices', type=int, default=128)
    p.add_argument('--count', type=int, default=2400, help='total measured updates per window')
    p.add_argument('--single-count', type=int, help='count at concurrency 1 (default: min(count,300), 0 uses count)')
    p.add_argument('--warmup', type=int, default=100, help='total warm updates per window')
    p.add_argument('--seed', type=int, default=4070)
    p.add_argument('--sample-ms', type=int, default=0, help='wait sampling interval, 0 disables')
    p.add_argument('--window-seconds', type=int, default=20, help='measured window cap')
    p.add_argument('--budget', type=int, default=150, help='run budget in seconds')
    args = p.parse_args()
    if args.compare:
        return compare(args.compare)
    if not (args.expect and args.out and os.getenv('PGDATABASE')):
        p.error('set PGDATABASE to a private empty DB and supply --expect and --out')
    if args.single_count is None:
        args.single_count = min(args.count, 300)
    validate(args)
    with open(args.out, 'x') as out:
        def emit(**record):
            line = json.dumps(record, sort_keys=True)
            print(line, file=out, flush=True)
            print(line, flush=True)
        try:
            run(args, emit)
        except Exception as exc:
            emit(kind='error', result='FAIL', error=str(exc))
            raise


if __name__ == '__main__':
    main()
