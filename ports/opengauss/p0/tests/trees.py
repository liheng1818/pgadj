"""Independent B+ tree validation including skew and structural changes."""
import random

from dense_promotion import add, remove, route
from lifecycle import DB, bucket, call, create_batch, graph, require, words


def collisions(n, slot=0, start=1):
    ids = []
    while len(ids) < n:
        if bucket(start) == slot:
            ids.append(start)
        start += 1
    return ids


def batch(db, ids, deleting=False, key=1, typ=7):
    op = 'delete_edge' if deleting else 'add_edge'
    tail = '' if deleting else f',{typ}'
    for offset in range(0, len(ids), 150):
        chunk = ids[offset:offset+150]
        ok = db.one(f'SELECT bool_and(pgadj_p0.{op}({key},{key},i{tail})) '
                    f'FROM unnest(ARRAY{chunk}::bigint[]) i')
        require(ok == 't', f'failed {op}')


def refs(db, x):
    return words(call(db, f'dense_refs({x})'))


def verify_skew(w, r):
    create_batch(w, 1, 3)
    ids = collisions(1450)
    batch(w, ids[:95])
    x = graph(w)[0][1]
    head = route(w, x, 7, ids[0])
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    before = graph(r), refs(r, x)
    # Successive inserts into an already saturated logical bucket force
    # local growth, even while other buckets have space.
    batch(w, ids[95:1350])
    require(route(w, x, 7, ids[-1]) == head, 'tree head moved')
    require(len(graph(w)[1]) == 1350, 'lost inserts')
    require(int(w.one('SELECT count(*) FROM pgadj_p0.dense WHERE shard=-7')) >= 3,
            'internal split not reached')
    require((graph(r), refs(r, x)) == before, 'old tree lost')
    r.query('COMMIT')
    more = ids[1350:]
    for i, eid in enumerate(reversed(more)):
        add(w, 1 if i % 2 else 2, 3 if i % 2 else 1, eid, 7)
    require(len(graph(r)[1]) == 1550, 'directional split')
    for i, eid in enumerate(reversed(more)):
        remove(w, 1 if i % 2 else 2, 3 if i % 2 else 1, eid)
    survivors = set(ids[1300:1350])
    deleted = ids[:1300]
    random.Random(11).shuffle(deleted)
    batch(w, deleted, True)
    require({k[2] for k in graph(r)[1]} == survivors, 'wrong survivors')
    batch(w, list(survivors), True)
    require(not graph(r)[1] and len(refs(r, x)) <= 65, 'empty subtree leaked')
    require(call(w, 'delete_person(1)') == 't' and not graph(r)[1], 'empty owner cleanup')
    print('multi-level tree, mixed directional splits, old snapshot, random deletes PASS', flush=True)


def fanout(w):
    call(w, "create_person(1,'v')")
    batch(w, list(range(1, 601)))
    x = graph(w)[0][1]
    n = len(refs(w, x))-1
    require(4 < n <= 64, 'no incremental splits')
    require(call(w, 'delete_person(1,true)') == 't' and not graph(w)[1], 'split detach')
    print(f'600 loops expanded from 4 to {n} independent shards PASS', flush=True)


if __name__ == '__main__':
    with DB() as writer, DB() as reader:
        require(not graph(writer)[0], 'use an empty disposable database')
        verify_skew(writer, reader)
        fanout(writer)
