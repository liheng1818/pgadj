"""Dynamic Dense promotion, cross-session visibility and atomic overflow."""
from lifecycle import DB, bucket, call, create_batch, graph, require, words
from transitions import layout


def add(db, s, d, eid, typ):
    require(call(db, f'add_edge({s},{d},{eid},{typ})') == 't', 'missing endpoint')


def remove(db, s, d, eid):
    require(call(db, f'delete_edge({s},{d},{eid})') == 't', 'missing edge')


def route(db, x, typ, eid=1):
    return int(call(db, f'dense_route({x},{typ},{eid})'))


def mixed(w, r):
    create_batch(w, 1, 3)
    # Both endpoints cross 94 on the same command. Move the largest type
    # even though the incoming edge is of another type.
    for i in range(1, 95):
        add(w, 1, 2, i, 65535 if i <= 70 else 3)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    old = layout(r), layout(r, 2), graph(r)
    x, y = old[0][0], old[1][0]
    w.query('BEGIN')
    add(w, 2, 1, 95, 3)
    require(layout(w)[2:] == (30, 25) and len(graph(w)[1]) == 190, 'wrong mixed XD')
    require((layout(r), layout(r, 2), graph(r)) == old, 'partial promotion visible')
    w.query('ROLLBACK')
    require((layout(w), layout(w, 2), graph(w)) == old, 'leak after rollback')
    add(w, 2, 1, 95, 3)
    require((layout(r), layout(r, 2), graph(r)) == old, 'UNDO lost old XD')
    r.query('COMMIT')
    for key, owner in [(1, x), (2, y)]:
        require(layout(r, key)[0] == owner and layout(r, key)[2:] == (30, 25), 'owner changed')
        require(route(r, owner, 65535) > 0 and not route(r, owner, 3), 'wrong migrated type')
        require(len(words(call(r, f'arcs({owner},65535)'))) == 140, 'wrong type selection')
    # The second promotion must wrap the existing direct group in a directory.
    saved = route(r, x, 65535)
    for i in range(96, 166):
        add(w, 2, 1, i, 3)
    require(layout(r)[1:] == (0, 5, 0) and route(r, x, 65535) == saved, 'old group replaced')
    require(route(r, x, 3) > 0 and len(graph(r)[1]) == 330, 'bad dual directory')
    add(w, 1, 1, 166, 65535)
    add(w, 1, 3, 167, 0)
    require(layout(r)[2:] == (5, 1) and len(graph(r)[1]) == 333, 'mixed inline failed')
    require(len(words(call(r, f'arcs({x},65535,-1)'))) == 2, 'missing loop')
    remove(w, 1, 1, 166)
    remove(w, 2, 1, 95)
    require(call(w, 'delete_edge(2,1,95)') == 'f', 'double delete')
    require(len(graph(r)[1]) == 330, 'bad Dense delete')
    require(call(w, 'delete_person(1,true)') == 't' and not graph(r)[1], 'dense detach failed')
    require(call(w, 'delete_person(2)') == 't' and call(w, 'delete_person(3)') == 't',
            'delete empty owners')
    require(not graph(r)[0], 'unreachable rows')
    print('dual promotion, rollback, old snapshot, XD+Dense, X1+Dense, multi-group and DETACH PASS')


def compact(db):
    db.query('BEGIN')
    try:
        create_batch(db, 1, 1)
        for i in range(95):
            add(db, 1, 1, i+1, i)
        x = layout(db)[0]
        require(route(db, x, 0) == -1 and route(db, x, 32) == -1 and
                not route(db, x, 33), 'tie break')
        for i in range(96, 104):
            add(db, 1, 1, i, 0)
        require(route(db, x, 0) > 0 and len(graph(db)[1]) == 103, 'ninth arc not grouped')
        remove(db, 1, 1, 2)
        require(not route(db, x, 1) and len(graph(db)[1]) == 102, 'compact delete')
        add(db, 1, 1, 104, 1)
        require(layout(db)[2:] == (94, 63) and len(graph(db)[1]) == 103, 'sparse re-entry')
    finally:
        db.query('ROLLBACK')
    print('compact types, deterministic selection, group conversion and re-entry PASS')


def overflow(db):
    db.query('BEGIN')
    try:
        create_batch(db, 1, 2)
        people = graph(db)[0]
        first, last = sorted(people, key=people.get)
        x = people[last]
        for i in range(1, 96):
            add(db, last, last, i, 0)
        require(layout(db, last)[1:] == (0, 5, 0), 'old XD still allocated')
        require(len(words(call(db, f'dense_refs({x})'))) == 5, 'expected four shards')
        n = sum(bucket(i) % 4 == 0 for i in range(1, 96))
        collisions = (i for i in range(100, 5000) if bucket(i) % 4 == 0)
        for _ in range(60-n):
            add(db, last, last, next(collisions), 0)
        before = graph(db)
        db.query('SAVEPOINT at_limit')
        refs = set(words(call(db, f'dense_refs({x})')))
        add(db, first, last, next(collisions), 0)
        require(refs < set(words(call(db, f'dense_refs({x})'))), 'local split replaced other heads')
        require(len(graph(db)[1]) == len(before[1])+2, 'split lost an arc')
        db.query('ROLLBACK TO SAVEPOINT at_limit')
        require(graph(db) == before, 'split rollback leaked data')
    finally:
        db.query('ROLLBACK')
    print('single type to four shards and atomic split rollback on second endpoint PASS')


if __name__ == '__main__':
    with DB() as writer, DB() as reader:
        require(not graph(writer)[0], 'use a fresh P0 database')
        mixed(writer, reader)
        compact(writer)
        overflow(writer)
