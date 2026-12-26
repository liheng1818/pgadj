"""Verify simultaneous, conflicting and structural writes on real backends."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

from dense_promotion import add, remove, route
from lifecycle import DB, bucket, call, graph, require, words
from migration_races import wait_for_locks
from transitions import layout


def degrees(db, key, typ=-1):
    return words(call(db, f'degree_counts({key},{typ})'))


def init(w, r, writer, pool, n, fanout):
    for key in range(1, n+3):
        call(w, f"create_person({key},'v',{fanout})")
    for eid in range(1, 95):
        add(w, 1, 2, eid, 7)
    x, y = layout(w, 1)[0], layout(w, 2)[0]
    pid = int(writer.one('SELECT pg_backend_pid()'))
    w.query('BEGIN')
    try:
        add(w, 1, 2, 95, 7)
        task = pool.submit(add, writer, 2, 1, 96, 7)
        wait_for_locks(r, [pid], [task])
        w.query('COMMIT')
    except Exception:
        w.query('ROLLBACK')
        raise
    task.result(timeout=10)
    require(len(graph(r)[1]) == 192 and degrees(r, x) == [95, 1, 0], 'missed promotion')
    require(degrees(r, y) == [1, 95, 0], 'bad peer degree')
    print('writer waited across dual promotion and used new route PASS', flush=True)
    return x, y


def assert_locks(r, pids, owners, wanted):
    sql = ("SELECT pid,mode,classid,objid FROM pg_locks WHERE locktype='advisory' "
           "AND objsubid=2 AND granted AND pid IN (" + ','.join(map(str, pids)) + ')')
    locks = {(int(pid), mode, (int(hi) << 24) | int(lo)) for pid, mode, hi, lo in r.query(sql)}
    for p in pids:
        for x in owners:
            require((p, 'ShareLock', x) in locks, 'missing shared owner lock')
            require((p, 'ExclusiveLock', x) not in locks, 'serialized on owner')
    got = {(pid, addr) for pid, mode, addr in locks if mode == 'ExclusiveLock' and addr >> 48 == 3}
    require(got == wanted, 'wrong physical shard locks')
    return len(got)


def wave(r, writers, pool, owners, batch, deleting=False, abort=False):
    pids = [int(w.one('SELECT pg_backend_pid()')) for w in writers]
    require(len(set(pids)) == len(writers), 'sessions not independent')
    x = owners[0]
    target = {(pid, route(r, key, 7, args[2])) for key in owners for pid, args in zip(pids, batch)}
    require(len({ref for _, ref in target}) == len(writers)*len(owners), 'not distinct shards')
    before = graph(r)
    old = degrees(r, x)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    require(degrees(r, x) == old, 'wrong start snapshot')
    tasks = []
    try:
        for w, args in zip(writers, batch):
            w.query('BEGIN')
            tasks.append(pool.submit(remove, w, *args) if deleting else pool.submit(add, w, *args, 7))
        for future in tasks:
            future.result(timeout=12)
        # All writes have finished, but NO writer has committed. Any common
        # exclusive lock or common updated tuple would prevent this point.
        held = assert_locks(r, pids, owners, target)
        require(graph(r) == before, 'uncommitted change leaked')
        for i, w in enumerate(writers):
            w.query('ROLLBACK' if abort and i % 2 else 'COMMIT')
        require(degrees(r, x) == old and graph(r) == before, 'old snapshot changed')
        r.query('COMMIT')
    except Exception:
        for w, future in zip(writers, tasks):
            if future.done():
                w.query('ROLLBACK')
        raise
    after = graph(r)
    expected = before[1].copy()
    for i, (s, d, eid) in enumerate(batch):
        if abort and i % 2:
            continue
        for a, b, e in [(s, d, eid)] + ([(d, s, -eid)] if d != s else []):
            key = (before[0][a], before[0][b], e, 7)
            if deleting:
                del expected[key]
            else:
                expected[key] += 1
    require(expected == after[1], 'incorrect commit or rollback set')
    for owner in owners:
        counts = [0, 0, 0]
        for a, b, eid, typ in expected:
            if a == owner and typ == 7:
                counts[2 if a == b else int(eid < 0)] += 1
        require(degrees(r, owner, 7) == counts, 'degree differs from committed set')
    print(f'wave PASS writers={len(writers)} held_shard_locks={held} '
          f'delete={deleting} partial_rollback={abort}', flush=True)


def conflicting(w, r, writer, pool, x, same):
    pid = int(writer.one('SELECT pg_backend_pid()'))
    # Same bucket at the same owner: wait, then append without a lost update.
    # A structural edit and a DETACH must also wait for an active Dense write.
    for j, expr in enumerate([f'add_edge(1,1,{same[1]},7)', 'add_edge(1,1,201,8)',
                              'delete_person(1,true)']):
        w.query('BEGIN')
        try:
            add(w, 1, 1, same[0], 7)
            task = pool.submit(call, writer, expr)
            wait_for_locks(r, [pid], [task])
            w.query('COMMIT' if j == 0 else 'ROLLBACK')
        except Exception:
            w.query('ROLLBACK')
            raise
        require(task.result(timeout=12) == 't', 'waiting writer failed')
        people, arcs = graph(r)
        if j == 0:
            require(degrees(r, x, 7)[2] == 2, 'lost same-shard update')
            remove(w, 1, 1, same[0])
        elif j == 1:
            require(degrees(r, x, 8) == [0, 0, 1] and degrees(r, x)[2] == 2, 'mixed count')
        else:
            require(1 not in people and not arcs, 'leak after concurrent detach')
    print('same shard, structure conflict, rollback and DETACH PASS', flush=True)


def churn(r, writers, pool, owners):
    # Consecutive EIDs, without steering unrelated writers away from each
    # other's buckets. Autocommit on every operation, reversing direction.
    batch = [(1, 2, 10000+i) if i % 3 else (2, 1, 10000+i)
             for i in range(12*len(writers))]
    before = graph(r)
    old = [degrees(r, x) for x in owners]

    def run_batch(w, work, deleting):
        for s, d, eid in work:
            if deleting:
                remove(w, s, d, eid)
            else:
                add(w, s, d, eid, 7)

    for deleting in (False, True):
        tasks = [pool.submit(run_batch, w, batch[i::len(writers)], deleting)
                 for i, w in enumerate(writers)]
        for task in tasks:
            task.result(timeout=30)
        after = graph(r)
        counts = [degrees(r, x) for x in owners]
        if deleting:
            require(after == before and counts == old, 'churn did not restore graph')
        else:
            extra = after[1] - before[1]
            require(len(extra) == 2*len(batch), 'wrong number of new arcs')
            for s, d, eid in batch:
                a, b = before[0][s], before[0][d]
                require(extra[a, b, eid, 7] == extra[b, a, -eid, 7] == 1, 'missing EID')
            for j, (a, b, loops) in enumerate(old):
                out = sum(s == j+1 for s, _, _ in batch)
                require(counts[j] == [a+out, b+len(batch)-out, loops], 'wrong churn degree')
    print(f'unsteered concurrent inserts={len(batch)} deletes={len(batch)} PASS', flush=True)


def run(n, fanout):
    with ExitStack() as stack:
        w, r, *writers = [stack.enter_context(DB()) for _ in range(n+2)]
        require(not graph(w)[0], 'use a fresh P0 database')
        for db in writers:
            db.query('SET statement_timeout=15000')
        keys = [[] for _ in range(fanout)]
        for eid in range(1000, 10000):
            keys[bucket(eid) % fanout].append(eid)
        with ThreadPoolExecutor(max_workers=n) as pool:
            x, y = init(w, r, writers[0], pool, n, fanout)
            roots = [call(w, f'dense_refs({o})') for o in (x, y)]
            paired = [(2, 1, keys[i][0]) if i % 2 else (1, 2, keys[i][0]) for i in range(n)]
            star = [(1, i+3, keys[i][1]) for i in range(n)]
            wave(r, writers, pool, (x, y), paired)
            wave(r, writers, pool, (x, y), paired, deleting=True)
            wave(r, writers, pool, (x,), star, abort=True)
            churn(r, writers, pool, (x, y))
            require(roots == [call(w, f'dense_refs({o})') for o in (x, y)], 'root/shard moved')
            conflicting(w, r, writers[0], pool, x, keys[0][2:4])


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--workers', type=int, default=8)
    parser.add_argument('--shards', type=int, choices=(4, 8, 16, 32, 64), default=32)
    args = parser.parse_args()
    require(2 <= args.workers <= args.shards, 'need at least one shard per writer')
    run(args.workers, args.shards)
