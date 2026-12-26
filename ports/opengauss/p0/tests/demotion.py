"""Delayed Dense compaction, snapshots, rollback and Ustore RowPtr reuse."""
import argparse
import time

from dense_promotion import add, remove, route
from lifecycle import DB, call, graph, require
from transitions import layout
from trees import batch, collisions, refs


def maintain(db, key=1):
    return int(call(db, f'maintain_dense({key})'))


def physical(db):
    return {int(ref): int(owner) for ref, owner in db.query(
        'SELECT pgadj_p0.ref(3,ctid),writes FROM pgadj_p0.dense')}


def shrink(w, r):
    call(w, "create_person(1,'hot')")
    batch(w, list(range(1, 601)))
    x = layout(w)[0]
    original = len(refs(w, x))
    batch(w, list(range(1, 513)), True)
    before = graph(w)
    require(maintain(w)>0 and len(refs(w, x)) < original, 'no buddy merge')
    require(graph(w) == before, 'merge changed adjacency')
    batch(w, list(range(513, 576)), True)
    maintain(w)
    require(route(w, x, 7)>0, 'premature demotion at 25')
    remove(w, 1, 1, 576)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = layout(r), graph(r), physical(r)
    w.query('BEGIN')
    require(maintain(w)>0 and not physical(w) and layout(w)[2:] == (30, 24), 'no XD')
    require(graph(w) == old[1] and graph(r) == old[1], 'changed graph')
    w.query('ROLLBACK')
    require((layout(w), graph(w), physical(w)) == old, 'rollback changed layout')
    require(maintain(w)>0 and not physical(w), 'committed demotion failed')
    w.query('VACUUM pgadj_p0.dense')
    require((layout(r), graph(r), physical(r)) == old, 'old snapshot changed')
    r.query('COMMIT')
    require(layout(r)[2:] == (30, 24) and layout(r)[0] == x and graph(r) == old[1], 'bad XD')
    require(maintain(w) == 0, 'maintenance not idempotent')
    require(call(w, 'delete_person(1,true)') == 't', 'cleanup')
    print('buddy merge, 25/24 boundary, XD demotion, rollback and old snapshot PASS', flush=True)


def selective(w):
    call(w, "create_person(1,'mixed')")
    batch(w, list(range(1, 96)))
    batch(w, list(range(96, 191)), typ=8)
    batch(w, list(range(191, 241)), typ=9)
    x = layout(w)[0]
    batch(w, list(range(1, 76)), True)
    saved = route(w, x, 8)
    maintain(w)
    require(route(w, x, 7)>0, 'sparse budget exceeded')
    batch(w, list(range(191, 200)), True, typ=9)
    old = graph(w)
    maintain(w)
    require(not route(w, x, 7) and route(w, x, 8)>0 and layout(w)[3]==61, 'wrong migration')
    require(saved in refs(w, x) and graph(w)==old, 'unrelated group lost')
    batch(w, list(range(96, 191)), True)
    require(maintain(w)>0 and not physical(w), 'empty group not removed')
    require(call(w, 'delete_person(1,true)') == 't' and not graph(w)[0], 'cleanup')
    print('selective type demotion, sparse budget and last empty group PASS', flush=True)


def tree_shrink(w):
    call(w, "create_person(1,'tree',64)")
    ids = collisions(160)
    batch(w, ids)
    x = layout(w)[0]
    head = route(w, x, 7, ids[0])
    n = len(refs(w, x))
    batch(w, ids[:120], True)
    require(len(refs(w, x)) < n and route(w, x, 7, ids[-1]) == head, 'lost stable head')
    require(int(call(w, f'word({head},0)')) == -3 and len(graph(w)[1]) == 40, 'not inline')
    batch(w, ids[120:-3], True)
    require(maintain(w)>0 and layout(w)[1:] == (0,5,3) and not physical(w), 'no X1')
    require(len(graph(w)[1])==3 and call(w,'delete_person(1,true)') == 't', 'cleanup')
    print('local tree to stable head at 40, Dense to X1 at 3 PASS', flush=True)


def recycle(w, r, timeout):
    for key in (1,2):
        call(w, f"create_person({key},'reuse',32)")
    batch(w, list(range(1, 96)))
    batch(w, list(range(1, 93)), True)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = physical(r)
    old_graph = graph(r)
    require(len(old) == 33, 'missing starting blocks')
    require(maintain(w)>0 and not physical(w), 'blocks not retired')
    w.query('VACUUM pgadj_p0.dense')
    batch(w, list(range(101,196)), key=2)
    require(old.keys().isdisjoint(physical(w)), 'live RowPtr reassigned')
    require(graph(r) == old_graph and physical(r)==old, 'old reader lost blocks')
    r.query('COMMIT')
    batch(w, [93,94,95], True, key=1)
    # The FSM can revisit a later batch first. Track every actually retired
    # physical address and alternate owners, including the first 33 above.
    retired = dict(old)
    current = 2
    until = time.monotonic()+timeout
    rounds = 0
    while time.monotonic()<until:
        retired.update(physical(w))
        batch(w, list(range(101,196)), True, key=current)
        require(maintain(w, current)>0 and not physical(w), 'leaked storage')
        w.query('VACUUM pgadj_p0.dense')
        current = 3-current
        batch(w, list(range(101,196)), key=current)
        rounds += 1
        now = physical(r)
        reused = [p for p in retired.keys() & now.keys() if retired[p] != now[p]]
        require(len(graph(r)[1])==95, 'recycled slot aliases another vertex')
        if reused:
            print(f'Dense RowPtr reuse PASS rounds={rounds} reassigned={len(reused)} '
                  f'ctid={call(r, f"pos({reused[0]})")}', flush=True)
            return
        time.sleep(.25)
    raise RuntimeError('no exact Dense RowPtr reuse within timeout')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--timeout', type=int, default=90)
    args = parser.parse_args()
    with DB() as writer, DB() as reader:
        require(not graph(writer)[0], 'use a fresh test database')
        shrink(writer, reader)
        selective(writer)
        tree_shrink(writer)
        recycle(writer, reader, args.timeout)
