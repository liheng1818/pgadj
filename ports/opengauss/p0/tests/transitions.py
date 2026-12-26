#!/usr/bin/env python3
"""X1/XD integration checks. Run against a private, empty openGauss 7 P0 install."""
import argparse

from lifecycle import DB, call, create_batch, graph, require


def layout(db, key=1):
    row, = db.query('SELECT x1ref,xdref,(pgadj_p0.frame(x1ref))[3],'
                    '(pgadj_p0.frame(x1ref))[4] FROM pgadj_p0.person p '
                    'JOIN pgadj_p0.x1 x ON pgadj_p0.pos(p.x1ref)=x.ctid '
                    f'WHERE p.kid={key}')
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
        require(call(db, 'add_edge(96,1,95)') == 't', 'promotion failed')
        require(layout(db)[2:] == (62, 62) and len(graph(db)[1]) == 190, 'bad compact split')
        db.query('ROLLBACK TO SAVEPOINT at_limit')
        require(graph(db) == (people, arcs), 'promotion rollback left a partial edge')
        require(call(db, 'delete_person(1,true)') == 't', 'detach failed')
        people, arcs = graph(db)
        require(len(people) == 95 and not arcs, 'orphan after XD detach')
    finally:
        db.query('ROLLBACK')
    print('growth, promotion rollback, detach PASS', flush=True)


def remove(db, i):
    s, d = (1, i+1) if i % 2 else (i+1, 1)
    require(call(db, f'delete_edge({s},{d},{i})') == 't', 'missing edge')


def shrink(db):
    db.query('BEGIN')
    try:
        create_batch(db, 1, 95)
        for i in range(1, 95):
            edge(db, i)
        x, prev, cap, _ = layout(db)
        require(call(db, 'delete_edge(1,95,94)') == 'f', 'wrong direction accepted')
        for i in range(94, 0, -1):
            # Delete in non-storage order to exercise hole filling.
            remove(db, 95-i)
            owner, ref, current, n = layout(db)
            expected = next(c for limit, c in [(3, 5), (10, 14), (22, 30),
                                                (46, 62), (94, 94)] if i-1 <= limit)
            require((owner, current, n) == (x, expected, i-1), f'shrink at {i}')
            require((cap == current) == (ref == prev), 'bad shrink relocation')
            if current != cap or n in (4, 11, 23, 47, 0):
                require(len(graph(db)[1]) == 2*n, 'loss during shrink')
            cap, prev = current, ref
        require(call(db, 'delete_edge(2,1,1)') == 'f', 'repeated delete')
        require(db.one('SELECT count(*) FROM pgadj_p0.xd') == '0', 'XD leak')
    finally:
        db.query('ROLLBACK')
    print('all shrink boundaries and return to X1 PASS', flush=True)


def hysteresis(db, cycles):
    db.query('BEGIN')
    try:
        create_batch(db, 1, 64)
        previous = 0
        for boundary, capacity in [(6, 14), (15, 30), (31, 62), (63, 94)]:
            for i in range(previous+1, boundary+1):
                edge(db, i)
            high = layout(db)
            require(high[2:] == (capacity, boundary), 'wrong upper tier')
            low = high[:3] + (boundary-1,)
            for _ in range(cycles):
                remove(db, boundary)
                require(layout(db) == low, 'unexpected shrink near upper boundary')
                edge(db, boundary)
                require(layout(db) == high, 'XD moved during oscillation')
            require(len(graph(db)[1]) == 2*boundary, 'loss during oscillation')
            previous = boundary
    finally:
        db.query('ROLLBACK')
    print(f'4 boundaries x {cycles} delete/insert cycles PASS', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cycles', type=int, default=25)
    args = parser.parse_args()
    require(args.cycles > 0, 'cycles must be positive')
    with DB() as db:
        require(not graph(db)[0], 'use a fresh P0 database')
        growth(db)
        shrink(db)
        hysteresis(db, args.cycles)
