"""EdgeRef relocation at every sparse capacity boundary. Dedicated empty DB."""
from p40 import Session, graph, profile, report, require
from p40_correctness import grow
from lifecycle import words


def sparse(db):
    db.nodes(100)
    x = db.one('SELECT x1ref FROM pgadj_p0.person WHERE kid=1')
    def image():
        return (db.one(f'SELECT xdref FROM pgadj_p0.x1 WHERE ctid=pgadj_p0.pos({x})'),
                words(db.one(f'SELECT pgadj_p0.frame({x})')))
    for n in range(1, 95):
        db.expect('EC', 1, n+1, [n], n)
        if n not in (1, 5, 6, 14, 15, 30, 31, 62, 63, 94):
            continue
        ref, before = image()
        db.query('BEGIN')
        old, new = grow(db, 1, 2, 1, n)
        require(old != new, 'expected physical relocation')
        db.query('COMMIT')
        newref, after = image()
        require(newref == ref and [i for i,(a,b) in enumerate(zip(before,after)) if a!=b]==[5],
                f'changed XD or shuffled other arcs at degree {n}')
        graph(db)
    db.clear_fixture()
    report(test='sparse', moves=10, unchanged_layout=True)


if __name__ == '__main__':
    with Session() as db:
        db.check_empty()
        require(profile(db)=='EdgeRef', 'EdgeRef database required')
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        sparse(db)
        db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
        report(result='PASS')
