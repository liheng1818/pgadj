"""Exercise a single Dense type beyond the old 64 x 60 capacity."""
from lifecycle import DB, call, graph, require, words
from tree_races import scan
from trees import batch


def capacity(db):
    require(not graph(db)[0], 'use an empty test database')
    call(db, "create_person(1,'v')")
    ids = list(range(1, 4609))
    batch(db, ids)
    people, arcs = graph(db)
    owner = people[1]
    rows = scan(db, owner)
    require(len(arcs) == len(rows) == len(ids), 'wrong traversal length')
    require(sorted(rows) == [(owner, i, 7, 0) for i in ids], 'missing or incorrect edge')
    require(scan(db, owner, limit=20) == rows[:20], 'incorrect early stop')
    require(list(words(call(db, f'degree_counts({owner})'))) == [0, 0, len(ids)], 'wrong degree')
    print('4608 same-type loops PASS', call(db, f'scan_profile({owner})'))


if __name__ == '__main__':
    with DB() as db:
        capacity(db)
