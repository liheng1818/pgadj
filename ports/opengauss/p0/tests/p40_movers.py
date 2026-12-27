"""Measure real Cypher UPDATEs that encounter an existing external Ustore value."""
import argparse
import os
import random

from p40 import Session, profile, report, require, graph
from p40_bench import N, window

VALUE = random.Random(4070).randbytes(3072).hex()


def positions(db):
    return {(s,t):pos for s,t,pos in db.query('SELECT src,dst,ctid FROM pgadj_p0.edge')}


def seed(db):
    db.check_empty()
    db.nodes(N)
    db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN large_value text')
    db.query(f"ALTER TABLE pgadj_p0.edge ALTER COLUMN large_value SET DEFAULT '{VALUE}'")
    for i in range(N):
        db.expect('EC',i+1,(i+64)%N+1,[10000+i],10000+i)
    db.query('ANALYZE pgadj_p0.edge')
    db.verify()
    require(int(db.one('SELECT count(*) FROM pgadj_p0.edge WHERE length(large_value)=6144'))==N,
            'expected long native column in every row')


def timed(db, mode, clients, iteration, step):
    pairs = [(i+1,(i+64)%N+1,10000+i+step) for i in range(N)]
    old = positions(db)
    with Session() as r:
        r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        snap = graph(r)
        window(mode,'EU',clients,pairs,iteration)
        new = positions(db)
        require(positions(r)==old and graph(r)==snap,'mixed old/new snapshot')
        r.expect('ER',1,65,[10000+step])
        r.query('COMMIT')
        r.expect('ER',1,65,[10001+step])
    require(new.keys()==old.keys() and len(new)==N,'endpoint mismatch')
    moved = sum(new[k]!=old[k] for k in new)
    crossed = sum(new[k].split(',')[0]!=old[k].split(',')[0] for k in new)
    db.verify([(s,d,v+1) for s,d,v in pairs])
    require(int(db.one(f"SELECT count(*) FROM pgadj_p0.edge WHERE large_value='{VALUE}'"))==N,
            'large value changed during relocation')
    report(mode=mode,clients=clients,iteration=iteration,updates=N,moved=moved,crossed_page=crossed)
    require(moved>0,'no CTID movement, check server storage and TOAST settings')


def main():
    p = argparse.ArgumentParser()
    p.add_argument('eid_db')
    p.add_argument('ref_db')
    args = p.parse_args()
    dbs = {'A':args.eid_db,'B':args.ref_db}
    for mode,name in dbs.items():
        os.environ['PGDATABASE']=name
        with Session() as db:
            require(profile(db)==mode and db.one('SELECT current_database()')==name,'wrong profile')
            db.check_empty()
    for mode,name in dbs.items():
        os.environ['PGDATABASE']=name
        with Session() as db:
            seed(db)
    step = 0
    for clients in (1,4):
        for iteration in range(1,4):
            for mode in ('AB' if iteration%2 else 'BA'):
                os.environ['PGDATABASE']=dbs[mode]
                with Session() as db:
                    timed(db,mode,clients,iteration,step)
            step += 1
    report(result='PASS')


if __name__=='__main__':
    main()
