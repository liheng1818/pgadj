#!/usr/bin/env python3
"""X1/XD integration checks. Run against a private, empty openGauss 7 P0 install."""
from lifecycle import DB, call, create_batch, expect_error, graph, require


def layout(db, key=1):
    row, = db.query('SELECT x1ref,xdref,(pgadj_p0.frame(x1ref))[3],'
                    '(pgadj_p0.frame(x1ref))[4] FROM pgadj_p0.person p '
                    'JOIN pgadj_p0.x1 x ON pgadj_p0.pos(p.x1ref)=x.ctid '
                    f'WHERE kid={key}')
    return tuple(map(int, row))


def edge(db, i):
    s, d = (1, i+1) if i % 2 else (i+1, 1)
    require(call(db, f'add_edge({s},{d},{i},{(i*997) % 65536})') == 't', 'edge failed')


def growth(db):
    db.query('BEGIN')
    try:
        create_batch(db, 1, 96)
        original = graph(db)[0]
        x, prev, cap, size = layout(db)
        require((prev, cap, size) == (0, 5, 0), 'invalid empty X1')
        for i in range(1, 95):
            edge(db, i)
            owner, ref, current, n = layout(db)
            expected = next(c for c in (5, 14, 30, 62, 94) if c >= i)
            require((owner, current, n) == (x, expected, i), f'layout at {i}')
            require((current == cap) == (prev == ref), f'wrong relocation at {i}')
            if current != cap or i in (5, 14, 30, 62, 94):
                people, arcs = graph(db)
                require(people == original and len(arcs) == 2*i, 'lost adjacency')
            cap, prev = current, ref
        db.query('SAVEPOINT at_limit')
        expect_error(db, 'add_edge(96,1,95)', 'sparse capacity exceeded')
        db.query('ROLLBACK TO SAVEPOINT at_limit')
        require(graph(db) == (people, arcs), 'overflow leaked a partial edge')
        require(call(db, 'delete_person(1,true)') == 't', 'detach failed')
        people, arcs = graph(db)
        require(len(people) == 95 and not arcs, 'orphan after XD detach')
    finally:
        db.query('ROLLBACK')
    print('growth, capacity rollback, detach PASS', flush=True)


if __name__ == '__main__':
    with DB() as db:
        require(not graph(db)[0], 'use a fresh P0 database')
        growth(db)
