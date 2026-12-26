#!/usr/bin/env python3
"""Ustore P0 integration + microbenchmark. One persistent libpq session per worker."""
import argparse
import collections
import ctypes as c
import json
import multiprocessing as mp
import os
import random
import time
import traceback
from pathlib import Path

CLOCK = time.monotonic
CASES = ('walk8', 'x1', 'xd', 'xd_far', 'hot1', 'hot32')


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def client_lib():
    # Use the openGauss client, including its authentication protocol.
    lib = c.CDLL(str(Path(os.environ['GAUSSHOME']) / 'lib/libpq.so'))
    ptr, string, num = c.c_void_p, c.c_char_p, c.c_int
    for name, restype, args in [
        ('PQconnectdbParams', ptr, [c.POINTER(string), c.POINTER(string), num]), ('PQstatus', num, [ptr]),
        ('PQerrorMessage', string, [ptr]), ('PQexec', ptr, [ptr, string]),
        ('PQresultStatus', num, [ptr]), ('PQntuples', num, [ptr]),
        ('PQnfields', num, [ptr]), ('PQgetvalue', string, [ptr, num, num]),
        ('PQclear', None, [ptr]), ('PQfinish', None, [ptr])
    ]:
        func = getattr(lib, name)
        func.argtypes, func.restype = args, restype
    return lib


class DB:
    def __init__(self, app='pgadj_p0_monitor'):
        self.lib = client_lib()
        # Some openGauss clients do not read PGPASSWORD automatically.
        params = {b'connect_timeout': b'10'}
        if os.getenv('PGPASSWORD'):
            params[b'password'] = os.environ['PGPASSWORD'].encode()
        strings = c.c_char_p * (len(params) + 1)
        self.conn = self.lib.PQconnectdbParams(strings(*params), strings(*params.values()), 0)
        require(self.conn, 'libpq could not allocate connection')
        if self.lib.PQstatus(self.conn) != 0:
            error = self.error()
            self.close()
            raise RuntimeError(error)
        self.query("SET application_name='" + app + "'")
        self.query('SET statement_timeout=60000')

    def error(self):
        return self.lib.PQerrorMessage(self.conn).decode(errors='replace').strip()

    def query(self, sql):
        lib = self.lib
        result = lib.PQexec(self.conn, sql.encode())
        try:
            if not result or lib.PQresultStatus(result) not in (1, 2):
                raise RuntimeError(self.error() + ' in ' + sql[:180])
            cols = range(lib.PQnfields(result))
            return [tuple(lib.PQgetvalue(result, i, j).decode() for j in cols)
                    for i in range(lib.PQntuples(result))]
        finally:
            if result:
                lib.PQclear(result)

    def one(self, sql):
        rows = self.query(sql)
        require(len(rows) == 1 and len(rows[0]) == 1, 'expected one value for ' + sql)
        return rows[0][0]

    def close(self):
        if self.conn:
            self.lib.PQfinish(self.conn)
            self.conn = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()


def check_snapshots(writer, refs):
    # Restore each route before taking the next snapshot.
    x, xd, dest = refs['x1'], refs['xd'], refs['hot32']
    with DB() as reader:
        for r, route in [(x[0], -1), (xd[0], 0), (dest[-1], 32)]:
            walk = f'SELECT pgadj_p0.walk({x[0]},1,{route})'
            change = f'SELECT pgadj_p0.replace_arc({r},{x[2]},17)'
            reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
            require(reader.one(walk) == str(x[1]), 'bad seed')
            writer.query('BEGIN')
            writer.one(change)
            require(writer.one(walk) == str(x[2]), 'own write missing')
            require(reader.one(walk) == str(x[1]), 'dirty adjacency')
            writer.query('ROLLBACK')
            require(writer.one(walk) == str(x[1]), 'rollback failed')
            writer.one(change)
            require(reader.one(walk) == str(x[1]), 'repeatable-read snapshot changed')
            reader.query('COMMIT')
            require(reader.one(walk) == str(x[2]), 'new snapshot failed')
            writer.one(f'SELECT pgadj_p0.replace_arc({r},{x[1]},18)')
            require(reader.one(walk) == str(x[1]), 'restore failed')


def state(db, case):
    if case in ('xd', 'xd_far'):
        field = 192 if case == 'xd_far' else 4
        rows = db.query(f'SELECT pgadj_p0.ref(2,ctid),payload[2],payload[3],payload[{field}] '
                        'FROM pgadj_p0.xd WHERE payload[1]=1')
    else:
        kind, table, where = (1, 'x1', 'flags=1') if case == 'x1' else (3, 'dense', 'shard>0')
        rows = db.query(f'SELECT pgadj_p0.ref({kind},ctid),writes,peer,eid '
                        f'FROM pgadj_p0.{table} WHERE {where}')
    return {int(r): (int(w), int(peer), int(eid)) for r, w, peer, eid in rows}


def references(db, n):
    rows = db.query('SELECT x1ref,pgadj_p0.word(x1ref,4) FROM pgadj_p0.person ORDER BY kid')
    require(len(rows) == n, 'unexpected node count')
    x, xd = zip(*[(int(a), int(b)) for a, b in rows])
    leaves = tuple(int(r[0]) for r in db.query(
        f'SELECT pgadj_p0.word(pgadj_p0.word({x[0]},5),i) FROM generate_series(1,32) i ORDER BY i'))
    require(len(set(leaves)) == 32, 'dense directory aliases')
    refs = {'x1': x, 'xd': xd, 'hot32': leaves, 'hot1': leaves[:1]}
    for case in ['x1', 'xd', 'hot32']:
        require(len(set(refs[case])) == len(refs[case]) and set(state(db, case)) == set(refs[case]),
                case + ' row identity mismatch')
    return refs


def worker(ch, wid, refs):
    try:
        with DB('pgadj_p0_worker') as db:
            db.query('PREPARE p0read(bigint) AS SELECT pgadj_p0.walk($1,8)')
            db.query('PREPARE p0write(bigint,bigint,bigint) AS SELECT pgadj_p0.replace_arc($1,$2,$3)')
            db.query('PREPARE p0far(bigint,bigint,bigint) AS SELECT pgadj_p0.replace_arc($1,$2,$3,true)')
            ch.send({'pid': int(db.one('SELECT pg_backend_pid()'))})
            vertices = refs['x1']
            n = len(vertices)
            while True:
                cmd = ch.recv()
                if cmd is None:
                    break
                case, start, seconds, epoch = cmd
                rng = random.Random(710000 + wid + (epoch % 2) * 1000)
                read = case == 'walk8'
                choices = vertices if read else refs['xd' if case == 'xd_far' else case]
                operation = 'p0far' if case == 'xd_far' else 'p0write'
                hist = collections.Counter()
                totals = {}
                calls = 0
                eid = (epoch << 48) + (wid << 32)
                time.sleep(max(0, start - CLOCK()))
                began = CLOCK()
                while CLOCK() < start + seconds:
                    i = rng.randrange(len(choices))
                    r = choices[i]
                    eid += 1
                    dest = vertices[rng.randrange(n)]
                    sql = f'EXECUTE p0read({r})' if read else f'EXECUTE {operation}({r},{dest},{eid})'
                    t = CLOCK()
                    result = int(db.one(sql))
                    elapsed = round((CLOCK() - t) * 1e6)
                    hist[elapsed] += 1
                    if read:
                        require(result == vertices[(i+8) % n], 'wrong 8-hop result')
                    else:
                        count, last, _, _ = totals.get(r, (0, 0, 0, 0))
                        require(result > last, 'non-increasing row counter')
                        totals[r] = (count + 1, result, dest, eid)
                    calls += 1
                ch.send({'calls': calls, 'finish': CLOCK(), 'late': began-start,
                         'hist': dict(hist), 'totals': totals})
    except Exception:
        ch.send({'error': traceback.format_exc()})
    finally:
        ch.close()


def receive(ch, timeout=90):
    require(ch.poll(timeout), 'client timeout')
    msg = ch.recv()
    require('error' not in msg, msg.get('error'))
    return msg


def lsn(db):
    hi, lo = db.one('SELECT pg_current_xlog_insert_location()').split('/')
    return (int(hi, 16) << 32) + int(lo, 16)


def undo(db):
    rows = db.query('SELECT curr_used_undo_size,total_undo_chain_len,max_undo_chain_len '
                    'FROM gs_stat_undo()')
    return list(rows[0]) if rows else None


def verify(before, after, results):
    expected = dict(before)
    for client in results:
        for r, (count, last, peer, eid) in client['totals'].items():
            current = expected[r]
            if len(current) == 3:
                current = (*current, current[0])
            n, p, e, seen = current
            expected[r] = (n+count, peer, eid, last) if last>seen else (n+count, p, e, seen)
    require(after.keys() == before.keys(), 'relocated or missing tuple')
    for r, row in expected.items():
        require(row[:3] == after[r] and (len(row) == 3 or row[0] == row[3]),
                f'lost update or unexpected final arc at {r}: expected {row}, got {after[r]}')


def summarize(hist):
    total = sum(hist.values())
    answer = {'mean_ms': round(sum(k*v for k, v in hist.items()) / total / 1000, 4)}
    seen = 0
    for us, count in sorted(hist.items()):
        seen += count
        for p in (50, 95, 99):
            if 100*seen >= total*p:
                answer.setdefault(f'p{p}_ms', us/1000)
    return answer


WAIT_SQL = """SELECT coalesce(w.wait_status,'unknown'),coalesce(w.wait_event,'-'),count(*)
FROM pg_stat_activity s LEFT JOIN pg_thread_wait_status w ON w.sessionid=s.sessionid
WHERE s.application_name='pgadj_p0_worker' AND s.state='active' GROUP BY 1,2"""


def window(db, pipes, case, duration, epoch, measure):
    before = {} if case == 'walk8' else state(db, case)
    snapshots = undo(db)
    waits = collections.Counter()
    samples = 0
    start = CLOCK()+0.35
    for ch in pipes:
        ch.send((case, start, duration, epoch))
    time.sleep(max(0, start-CLOCK()-0.02))
    wal = lsn(db)
    while CLOCK() < start+duration:
        time.sleep(min(0.2, max(0, start+duration-CLOCK())))
        if CLOCK() >= start+duration:
            break
        for status, event, count in db.query(WAIT_SQL):
            waits[status+'/'+event] += int(count)
        samples += 1
    results = [receive(p) for p in pipes]
    wal = lsn(db)-wal
    require(wal >= 0, 'WAL position went backwards')
    finished = max(item['finish'] for item in results)
    calls = sum(item['calls'] for item in results)
    require(all(item['calls'] > 0 for item in results), 'one or more idle clients')
    if before:
        verify(before, state(db, case), results)
    hist = collections.Counter()
    for item in results:
        hist.update(item['hist'])
    return dict(case=case, clients=len(pipes), phase='timed' if measure else 'warmup',
                calls=calls, tps=round(calls/(finished-start), 2),
                max_start_lag_ms=round(max(item['late'] for item in results)*1000, 2),
                wal_bytes_per_op=round(wal/calls, 1), wait_samples=samples,
                mean_backends={k: round(v/samples, 3) for k, v in waits.items()},
                undo_before=snapshots, undo_after=undo(db), checked=True, **summarize(hist))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--clients', default='1,32,96')
    parser.add_argument('--seconds', type=int, default=10)
    parser.add_argument('--warmup', type=int, default=2)
    parser.add_argument('--nodes', type=int, default=8192)
    parser.add_argument('--out', default='p0-results.jsonl')
    args = parser.parse_args()
    levels = [int(v) for v in args.clients.split(',')]
    require(len(levels) <= 32, 'too many concurrency levels')
    require(1 <= min(levels) <= max(levels) <= 256 and args.seconds >= 1 and args.warmup >= 0,
            'invalid concurrency or duration')
    require(16 <= args.nodes <= 1000000 and os.environ.get('PGDATABASE'), 'set PGDATABASE, nodes >= 16')
    ctx = mp.get_context('spawn')
    workers, pipes = [], []
    with DB() as db, open(args.out, 'x', encoding='utf8') as output:
        def record(fields):
            line = json.dumps(fields, ensure_ascii=False)
            print(line, flush=True)
            print(line, file=output, flush=True)
        version = db.one('SELECT version()')
        require('opengauss' in version.lower() and '7.0.0' in version, version)
        require(db.one('SELECT count(*) FROM pgadj_p0.person') == '0', 'use a fresh P0 database')
        db.query(WAIT_SQL)
        undo(db)
        lsn(db)
        db.query('SET statement_timeout=600000')
        require(int(db.one(f'SELECT pgadj_p0.seed({args.nodes})')) == args.nodes, 'seed failed')
        refs = references(db, args.nodes)
        check_snapshots(db, refs)
        record(dict(version=version, nodes=args.nodes, snapshot_check=True,
                    dense_leaf_pages=len({(r >> 16) & 0xffffffff for r in refs['hot32']})))
        try:
            for wid in range(max(levels)):
                master, child = ctx.Pipe()
                proc = ctx.Process(target=worker, args=(child, wid, refs))
                proc.start()
                child.close()
                workers.append(proc)
                pipes.append(master)
            sessions = [receive(ch)['pid'] for ch in pipes]
            require(len(set(sessions)) == len(pipes), 'expected a dedicated backend per client')
            epoch = 0
            for case in CASES:
                for level in levels:
                    for duration, measure in [(args.warmup, False), (args.seconds, True)]:
                        if duration:
                            epoch += 1
                            record(window(db, pipes[:level], case, duration, epoch, measure))
            require(references(db, args.nodes) == refs, 'directory changed')
            record({'result': 'PASS', 'timed_windows': len(CASES)*len(levels)})
        finally:
            for pipe in pipes:
                try:
                    pipe.send(None)
                except (EOFError, OSError):
                    pass
            for proc in workers:
                proc.join(3)
                if proc.is_alive():
                    proc.terminate()
                    proc.join()
            for pipe in pipes:
                pipe.close()


if __name__ == '__main__':
    main()
