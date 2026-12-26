"""Two-phase crash fixture. Never stops or starts the database itself."""
import argparse
import time

from dense_promotion import add, remove, route
from demotion import maintain
from lifecycle import DB, call, create_batch, graph, require, words
from tree_races import scan
from trees import batch, collisions


def fixture(k):
    return list(range(k*1000+1, k*1000+96))


def skew(k):
    return collisions(145, 0, k*1000000)


def prepare(tx, durable):
    require(not graph(tx)[0], 'use an empty disposable database')
    require(tx.one('SHOW fsync') == 'on' and durable.one('SHOW synchronous_commit') == 'on',
            'requires durable settings')
    create_batch(tx, 1, 4)
    for k in (1, 2, 3, 4):
        batch(tx, fixture(k), key=k)
        if k in (2, 3):
            batch(tx, fixture(k)[:-3], True, k)
    tx.query('BEGIN')
    require(maintain(tx, 3)>0, 'uncommitted demotion')
    batch(tx, skew(4), key=4)
    require(len(graph(tx)[1]) == 341, 'bad in-flight image')
    # Flush dirty uncommitted pages, then create committed redo past this checkpoint.
    durable.query('CHECKPOINT')
    batch(durable, skew(1), key=1)
    require(maintain(durable, 2)>0, 'committed demotion')
    print('READY: committed tree + demotion and in-flight tree + demotion', flush=True)
    for _ in range(180):
        time.sleep(1)
        tx.one('SELECT 1')
    tx.query('ROLLBACK')
    raise RuntimeError('no external crash during test window')


def verify(db):
    people, arcs = graph(db)
    require(set(people) == {1, 2, 3, 4}, 'wrong owner set')
    all_eids = set()
    for k, x in people.items():
        ids = fixture(k)[-3:] if k in (2, 3) else fixture(k)
        if k == 1:
            ids += skew(k)
        all_eids.update(ids)
        require(sorted(scan(db, x)) == sorted((x, eid, 7, 0) for eid in ids), 'wrong recovered arcs')
        require(words(call(db, f'degree_counts({x})')) == [0,0,len(ids)], 'wrong counts')
        require((route(db, x, 7)>0) == (k != 2), 'wrong recovered layout')
        prof = words(call(db, f'scan_profile({x})'))
        require((prof[7]>0) == (k == 1), 'wrong recovered tree')
    require({key[2] for key in arcs} == all_eids, 'unexpected committed EIDs')
    add(db, 1, 4, 8000000, 7)
    remove(db, 1, 4, 8000000)
    require(graph(db)==(people, arcs), 'post-recovery mutation failed')
    print(f'WAL recovery PASS: owners={len(people)}, edges={len(arcs)}, post-recovery write PASS')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('phase', choices=['prepare', 'verify'])
    args = parser.parse_args()
    with DB() as writer:
        if args.phase == 'prepare':
            with DB() as other:
                prepare(writer, other)
        else:
            verify(writer)
