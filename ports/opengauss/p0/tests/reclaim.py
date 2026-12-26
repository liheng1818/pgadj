#!/usr/bin/env python3
"""Cross-session XD migration, rollback, undo visibility and real RowPtr reuse."""
import argparse
import time

from lifecycle import DB, call, create_batch, graph, require
from transitions import edge, layout, remove


def snapshot_step(w, r, index, adding):
    op = edge if adding else remove
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = layout(r), graph(r)
    w.query('BEGIN')
    try:
        op(w, index)
        require(layout(w)[1] != old[0][1], 'expected migration')
        require((layout(r), graph(r)) == old, 'uncommitted migration visible')
    finally:
        w.query('ROLLBACK')
    require((layout(w), graph(w)) == old, 'rollback changed references')
    op(w, index)
    after = layout(w), graph(w)
    require(after[0][0] == old[0][0] and after[0][1] != old[0][1], 'bad publication')
    require(after[0][3] == old[0][3] + (1 if adding else -1), 'degree mismatch')
    require((layout(r), graph(r)) == old, 'old XD lost after commit')
    r.query('COMMIT')
    require((layout(r), graph(r)) == after, 'fresh snapshot missed migration')


def snapshots(w, r):
    create_batch(w, 1, 95)
    for i in range(1, 95):
        if i in (6, 15, 31, 63):
            snapshot_step(w, r, i, True)
        else:
            edge(w, i)
    for i in range(94, 0, -1):
        if i in (47, 23, 11, 4):
            snapshot_step(w, r, i, False)
        else:
            remove(w, i)
    require(not graph(w)[1], 'edges after shrink')
    print('8 migration snapshots and 8 rollbacks PASS', flush=True)


def xd_map(db):
    return {int(xd): int(owner) for xd, owner in
            db.query('SELECT pgadj_p0.ref(2,ctid),payload[2] FROM pgadj_p0.xd')}


def batch(db, adding, start=4, reverse=False):
    # Alternate physical allocation order without asking Ustore for any TID.
    key = '(96-i)' if reverse else 'i'
    func = 'add_edge' if adding else 'delete_edge'
    result = db.one(f'SELECT bool_and(pgadj_p0.{func}({key},{key},{key}*100+j)) '
                    f'FROM generate_series(1,95) i, generate_series({start},6) j')
    require(result == 't', 'self-loop batch failed')


def recycle(w, r, timeout):
    batch(w, True, start=1)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = xd_map(r)
    require(len(old) == 95, 'expected one XD per owner')
    old_graph = graph(r)
    batch(w, False)
    require(not xd_map(w), 'old XD left reachable')
    w.query('VACUUM pgadj_p0.xd')
    batch(w, True, reverse=True)
    require(old.keys().isdisjoint(xd_map(w)), 'old RowPtr reused before reader closed')
    require(graph(r) == old_graph and xd_map(r) == old, 'old snapshot failed after VACUUM')
    r.query('COMMIT')
    require(graph(r) == old_graph, 'unexpected edges before churn')

    # Payload bytes can be reused sooner than slot numbers. Apply bounded
    # churn, accepting only a different owner at the *same* page AND slot.
    until = time.monotonic() + timeout
    cycles = 0
    while time.monotonic() < until:
        cycles += 1
        batch(w, False)
        require(not xd_map(w), 'unreferenced XD row')
        w.query('VACUUM pgadj_p0.xd')
        batch(w, True, reverse=bool(cycles % 2))
        now = xd_map(w)
        require(graph(r) == old_graph, 'new allocation lost or aliased adjacency')
        reused = [ref for ref in old.keys() & now.keys() if old[ref] != now[ref]]
        if reused:
            ref = reused[0]
            print(f'XD reuse PASS: cycles={cycles}, reassigned={len(reused)}, '
                  f'ctid={call(r, f"pos({ref})")}, owners={old[ref]}->{now[ref]}', flush=True)
            return
        time.sleep(.2)
    raise RuntimeError('no XD RowPtr reassigned; inspect the undo horizon and free space')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--timeout', type=int, default=90)
    args = parser.parse_args()
    with DB() as writer, DB() as reader:
        require(not graph(writer)[0], 'use a fresh P0 database')
        snapshots(writer, reader)
        recycle(writer, reader, args.timeout)
