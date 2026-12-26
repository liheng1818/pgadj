"""Exercise structural lock handoff and the bounded native traversal."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

from dense_promotion import add, remove, route
from lifecycle import DB, call, create_batch, graph, require, words
from migration_races import wait_for_locks
from trees import batch, collisions, refs


def scan(db, owner, typ=-1, direction=0, peer=0, limit=-1):
    rows = db.query(f'SELECT * FROM pgadj_p0.neighbors({owner},{typ},{direction},{peer},{limit})')
    return [tuple(map(int, row)) for row in rows]


def verify(db, key):
    people, arcs = graph(db)
    owner = people[key]
    expected = [(p, abs(e), t, 0 if p == a else (1 if e > 0 else -1))
                for a, p, e, t in arcs.elements() if a == owner]
    full = scan(db, owner)
    require(Counter(full) == Counter(expected), 'incorrect traversal')
    for t in [-1, 0, 7, 65535, 41]:
        for d in [-1, 0, 1]:
            for target in (0, people[1], people[2], people[3]):
                want = [v for v in full if (t == -1 or v[2] == t)
                        and (not target or target == v[0]) and (not d or v[3] in (0, d))]
                require(scan(db, owner, t, d, target) == want, f'filter mismatch {t} {d} {target}')
                require(scan(db, owner, t, d, target, 3) == want[:3], 'early stop')
    require(not scan(db, owner, limit=0), 'zero limit')
    return full


def race(w, r, waiter, pool):
    create_batch(w, 1, 3)
    a = collisions(200, 0)
    b = collisions(35, 1)
    batch(w, a[:60]+b)
    x = graph(w)[0][1]
    pid = int(waiter.one('SELECT pg_backend_pid()'))
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = scan(r, x), refs(r, x)
    w.query('BEGIN')
    try:
        add(w, 1, 1, a[60], 7)
        require(len(refs(w, x)) > len(old[1]), 'no split')
        task = pool.submit(add, waiter, 1, 1, a[61], 7)
        wait_for_locks(r, [pid], [task])
        w.query('COMMIT')
    except Exception:
        w.query('ROLLBACK')
        raise
    task.result(timeout=10)
    require((scan(r, x), refs(r, x)) == old, 'old snapshot lost split')
    r.query('COMMIT')
    require(len(verify(r, 1)) == 97, 'lost waiter after split')
    head = route(w, x, 7, a[0])
    # Multiple leaves with overlapping peer ranges and mixed direction.
    for i in range(62, 190):
        s, d = [(1, 2), (3, 1), (2, 1), (1, 3)][i % 4]
        add(w, s, d, a[i], 7)
    batch(w, list(range(1000001, 1000011)), typ=65535)
    add(w, 2, 1, 1000011, 0)
    verify(r, 1)
    verify(r, 2)
    prof = words(call(r, f'scan_profile({x},7)'))
    narrow = words(call(r, f'scan_profile({x},7,1,{graph(r)[0][2]})'))
    require(prof[2] == 0 and prof[8] >= 2 and narrow[9] and narrow[7] < prof[7], 'no pruning')
    require(words(call(r, f'scan_profile({x},7,0,0,1)'))[0:2] == [1, 1], 'limit scanned tail')
    print(f'concurrent split, cursor filters and pruning PASS full={prof} peer={narrow}', flush=True)
    w.query('BEGIN')
    try:
        remove(w, 1, 1, a[0])
        require(int(call(r, 'maintain_dense(1)')) == -1, 'busy maintenance did not defer')
        task = pool.submit(add, waiter, 1, 1, a[190], 7)
        wait_for_locks(r, [pid], [task])
        w.query('ROLLBACK')
    except Exception:
        w.query('ROLLBACK')
        raise
    task.result(timeout=10)
    require(route(w, x, 7, a[0]) == head, 'unstable tree head')
    before = verify(r, 1)
    require(len(before) == 237, 'rollback race')
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    require(scan(r, x) == before, 'old view')
    for i in range(62, 190):
        s, d = [(1, 2), (3, 1), (2, 1), (1, 3)][i % 4]
        remove(w, s, d, a[i])
    batch(w, a[:42]+b, True)
    require(len(verify(w, 1)) == 32, 'bad shrink')
    # A structural rollback must leave the old group usable by a waiter.
    w.query('BEGIN')
    try:
        require(int(call(w, 'maintain_dense(1)')) > 0, 'demotion missing')
        task = pool.submit(add, waiter, 1, 1, a[191], 7)
        wait_for_locks(r, [pid], [task])
        w.query('ROLLBACK')
    except Exception:
        w.query('ROLLBACK')
        raise
    task.result(timeout=10)
    w.query('BEGIN')
    try:
        require(int(call(w, 'maintain_dense(1)')) > 0, 'demotion after rollback')
        task = pool.submit(add, waiter, 1, 1, a[192], 7)
        wait_for_locks(r, [pid], [task])
        w.query('COMMIT')
    except Exception:
        w.query('ROLLBACK')
        raise
    try:
        task.result(timeout=10)
    except RuntimeError as exc:
        require('Dense route changed' in str(exc), str(exc))
        add(waiter, 1, 1, a[192], 7)
    else:
        raise RuntimeError('stale shared guard allowed a sparse mutation')
    require(scan(r, x) == before, 'old snapshot lost after reclamation')
    r.query('COMMIT')
    require(len(verify(r, 1)) == 34 and not refs(r, x), 'new layout missing')
    print('tree update rollback, nonblocking maintenance, waiting writer, snapshot across demotion PASS')


if __name__ == '__main__':
    with DB() as w, DB() as r, DB() as waiter, ThreadPoolExecutor(max_workers=1) as pool:
        require(not graph(w)[0], 'use an empty test database')
        race(w, r, waiter, pool)
