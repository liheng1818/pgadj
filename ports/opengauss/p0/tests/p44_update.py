"""Verify physical movement and contents on a fresh database."""
from p40 import Session, profile, report, require, update_pairs
from p40_movers import VALUE, positions


def exercise(db, wide, size=128):
    db.nodes(size)
    if wide:
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        db.query(f"ALTER TABLE pgadj_p0.edge ALTER COLUMN payload SET DEFAULT '{VALUE}'")
    # Each worker touches a disjoint endpoint set. XD for the narrow
    # fixture and inline X1 for the external-value fixture.
    base = [(k, (k-1+d)%size+1, 1000*d+k) for d in range(1,1 if wide else 9)
            for k in range(1,size+1)]
    pairs = [(k,(k-1+32)%size+1,20000+k) for k in range(1,size+1)]
    for s,t,v in base+pairs:
        db.expect('EC',s,t,[v],v)
    db.query('ANALYZE pgadj_p0.edge')
    db.verify(base+pairs)
    for clients in (1,4):
        for _ in range(4):
            before = positions(db)
            update_pairs(clients, pairs)
            after = positions(db)
            moved = sum(after[k]!=v for k,v in before.items())
            require(moved==(size if wide else 0), f'unexpected movement {moved}')
            pairs = [(s,t,v+1) for s,t,v in pairs]
            db.verify(base+pairs)
    db.clear_fixture()
    if wide:
        db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')


if __name__=='__main__':
    with Session() as db:
        db.check_empty()
        profile(db)
        for wide in (False,True):
            exercise(db,wide)
        report(result='PASS')
