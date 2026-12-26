"""Fixed-request, fully checked diagnostic windows for a disposable mutable graph."""
import argparse
import collections
import json
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

from bench import DB, WAIT_SQL, lsn, require, summarize, undo
from dense_promotion import add, remove
from lifecycle import call, graph, words
from trees import collisions

FIELDS = ('rows', 'examined', 'xd', 'directory', 'groups', 'shards', 'internal',
          'leaves', 'height', 'pruned')


def layout(db, owner):
    profile = words(call(db, f'scan_profile({owner},7)'))
    pages = db.one('SELECT count(DISTINCT (pgadj_p0.ref(3,ctid)>>16)) '
                   f'FROM pgadj_p0.dense WHERE writes={owner} AND shard IN (-3,-5)')
    return dict(zip(FIELDS, profile), shard_pages=int(pages))


def window(db, clients, keys, pool, owner, case, distribution):
    num = len(clients)
    before = layout(db, owner)
    on_start = threading.Barrier(num+1, timeout=30)
    baseline = undo(db)
    waits = collections.Counter()
    samples = 0
    read = f'SELECT count(*) FROM pgadj_p0.neighbors({owner},7,1,0,20)'

    def work(conn, ids):
        hist = collections.Counter()
        on_start.wait()
        began = time.monotonic()
        for eid in ids:
            start = time.monotonic()
            if case == 'EC':
                add(conn, 1, 2, eid, 7)
            elif case == 'ED':
                remove(conn, 1, 2, eid)
            else:
                require(conn.one(read) == '20', 'wrong traversal size')
            hist[round((time.monotonic()-start)*1e6)] += 1
        return began, time.monotonic(), hist

    tasks = [pool.submit(work, conn, keys[i::num]) for i, conn in enumerate(clients)]
    wal = lsn(db)
    on_start.wait()
    while not all(t.done() for t in tasks):
        for status, event, count in db.query(WAIT_SQL):
            waits[status+'/'+event] += int(count)
        samples += 1
        time.sleep(.05)
    delta = lsn(db)-wal
    finished = [t.result() for t in tasks]
    duration = max(v[1] for v in finished)-min(v[0] for v in finished)
    histogram = sum((v[2] for v in finished), collections.Counter())
    require(sum(histogram.values()) == len(keys), 'unaccounted request')
    result = dict(case=case, distribution=distribution, clients=num, calls=len(keys),
                  seconds=round(duration, 4), tps=round(len(keys)/duration, 2),
                  wal_bytes_per_call=round(delta/len(keys), 2), wait_samples=samples,
                  mean_backends={k: round(v/samples, 3) for k, v in waits.items()},
                  undo_before=baseline, undo_after=undo(db),
                  before=before, after=layout(db, owner), **summarize(histogram))
    people, arcs = graph(db)
    expected = set(range(1, 96))
    if case != 'ED':
        expected.update(keys)
    require(len(arcs)==2*len(expected) and
            all(arcs[owner, people[2], eid, 7] == 1 for eid in expected),
            'edge set did not match requests')
    require(result['after']['rows'] == len(expected), 'native count mismatch')
    print(json.dumps(result), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--clients', type=int, default=4)
    parser.add_argument('--requests', type=int, default=512, help='total in each of three windows')
    parser.add_argument('--shards', type=int, choices=(1,2,4,8,16,32,64), default=1)
    parser.add_argument('--distribution', choices=('sequential', 'one-bucket'), default='sequential')
    args = parser.parse_args()
    require(1 <= args.clients <= args.requests, 'need at least one call per connection')
    ids = (list(range(1000, 1000+args.requests)) if args.distribution == 'sequential'
           else collisions(args.requests, start=1000))
    with ExitStack() as stack:
        db = stack.enter_context(DB())
        require(not graph(db)[0], 'use an empty test database')
        workers = [stack.enter_context(DB('pgadj_p0_worker')) for _ in range(args.clients)]
        for kid in (1, 2):
            call(db, f"create_person({kid},'hub',{args.shards})")
        for i in range(1, 96):
            add(db, 1, 2, i, 7)
        x = graph(db)[0][1]
        with ThreadPoolExecutor(max_workers=args.clients) as executor:
            for op in ('EC', 'first20', 'ED'):
                window(db, workers, ids, executor, x, op, args.distribution)
        print(json.dumps(dict(result='PASS', timed_windows=3)))
