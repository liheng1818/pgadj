#!/usr/bin/env python3
"""Deterministic migration races on independent openGauss connections."""
import argparse
import time
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

from lifecycle import DB, call, create_batch, graph, require
from transitions import edge, layout, remove


def wait_for_locks(monitor, pids, tasks):
    until = time.monotonic() + 10
    ids = ','.join(str(p) for p in pids)
    while time.monotonic() < until:
        blocked = monitor.one("SELECT count(DISTINCT pid) FROM pg_locks WHERE "
                              f"locktype='advisory' AND NOT granted AND pid IN ({ids})")
        if int(blocked) == len(tasks):
            return
        for future in tasks:
            if future.done():
                raise RuntimeError(f'writer did not wait: {future.result()}')
        time.sleep(.01)
    raise RuntimeError('did not observe all server-side waiters')


def workers_run(worker, operation, indexes):
    for i in indexes:
        operation(worker, i)


def migrations(w, r, workers, pool):
    create_batch(w, 1, 100)
    for i in range(1, 6):
        edge(w, i)
    owner = layout(w)[0]
    pids = [int(db.one('SELECT pg_backend_pid()')) for db in workers]
    require(len(set(pids)) == len(workers), 'worker sessions must be distinct')
    observed = 0
    # At each boundary a real uncommitted migration holds the owner lock.
    # Its followers must wait, then recompute from the committed image.
    for first, last, capacity in [(6,14,14), (15,30,30), (31,62,62), (63,94,94),
                                  (47,24,62), (23,12,30), (11,5,14), (4,1,5)]:
        adding = first < last
        op = edge if adding else remove
        if first == 47:
            for i in range(94, 47, -1):
                remove(w, i)
        r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        before = layout(r), graph(r)
        w.query('BEGIN')
        try:
            op(w, first)
            require(layout(w)[2] == capacity, 'holder did not migrate')
            step = 1 if adding else -1
            indexes = list(range(first+step, last+step, step))
            tasks = [pool.submit(workers_run, db, op, indexes[i::len(workers)])
                     for i, db in enumerate(workers) if i < len(indexes)]
            wait_for_locks(r, pids, tasks)
            observed += len(tasks)
            require((layout(r),graph(r)) == before, 'reader saw uncommitted migration')
            w.query('COMMIT')
        except Exception:
            w.query('ROLLBACK')
            raise
        for result in tasks:
            result.result(timeout=20)
        require((layout(r), graph(r)) == before, 'old snapshot changed during race')
        r.query('COMMIT')
        x, ref, cap, n = layout(r)
        require((x,cap,n) == (owner,capacity,last if adding else last-1), 'wrong final tier')
        require(ref != before[0][1] and len(graph(r)[1]) == 2*n, 'leaked XD or lost arc')
    print(f'8 migration races PASS, observed_waiters={observed}', flush=True)


def reciprocal_race(w, r, workers, pool):
    # Both endpoints are full. A reversed write must wait for the first
    # promotion to abort, then publish two new XDs in a single transaction.
    for eid in range(1, 6):
        require(call(w, f'add_edge(1,2,{eid})') == 't', 'parallel edge failed')
    pid = int(workers[0].one('SELECT pg_backend_pid()'))
    w.query('BEGIN')
    try:
        require(call(w, 'add_edge(1,2,6,0)') == 't', 'holder failed')
        require(all(layout(w, k)[2:] == (14, 6) for k in (1, 2)), 'partial promotion')
        future = pool.submit(call, workers[0], 'add_edge(2,1,7,65535)')
        wait_for_locks(r, [pid], [future])
        independent = pool.submit(call, workers[1], 'add_edge(3,4,8)')
        require(independent.result(timeout=5) == 't', 'unrelated owners blocked')
    finally:
        w.query('ROLLBACK')
    require(future.result(timeout=10) == 't', 'reversed writer failed')
    people, arcs = graph(r)
    require(len(arcs) == 14 and arcs[people[2], people[1], 7, 65535] == 1,
            'reversed adjacency lost after rollback')
    require(all(layout(r, k)[2:] == (14, 6) for k in (1, 2)), 'partial retry')
    for eid in range(1, 6):
        require(call(w, f'delete_edge(1,2,{eid})') == 't', 'parallel delete failed')
    for args in ('2,1,7', '3,4,8'):
        require(call(w, f'delete_edge({args})') == 't', 'cleanup failed')
    require(not graph(r)[1], 'leaked edge after rollback race')
    print('reciprocal promotion after rollback and independent writes PASS', flush=True)


def detach_races(w, r, workers, pool):
    # All initial edges are gone. Removing 2 must see 1's new XD, while
    # removing 1 must also handle a concurrent deletion of a direct peer.
    for i in range(1, 6):
        edge(w, i)
    pid = int(workers[0].one('SELECT pg_backend_pid()'))
    for index, (first, second) in enumerate([
            ('add_edge(1,7,6)', 'delete_person(2,true)'),
            ('delete_person(3,true)', 'delete_person(1,true)')]):
        w.query('BEGIN')
        try:
            require(call(w, first) == 't', 'holder failed')
            future = pool.submit(call, workers[0], second)
            wait_for_locks(r, [pid], [future])
            w.query('COMMIT')
        except Exception:
            w.query('ROLLBACK')
            raise
        require(future.result(timeout=10) == 't', 'waiting detach failed')
        people, arcs = graph(r)
        if index == 0:
            require(2 not in people and len(arcs) == 10 and layout(r)[2:] == (14,5),
                    'detach lost a peer migration')
        else:
            require(not arcs and not {1,2,3} & people.keys(), 'adjacent detach failed')
    print('migration vs DETACH, adjacent DETACH PASS', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--workers', type=int, default=8)
    args = parser.parse_args()
    require(2 <= args.workers <= 32, 'use 2 to 32 workers')
    with ExitStack() as stack:
        sessions = [stack.enter_context(DB()) for _ in range(args.workers+2)]
        w, r, *workers = sessions
        require(not graph(w)[0], 'use an empty P0 database')
        with ThreadPoolExecutor(max_workers=args.workers) as pool:
            migrations(w, r, workers, pool)
            reciprocal_race(w, r, workers, pool)
            detach_races(w, r, workers, pool)
