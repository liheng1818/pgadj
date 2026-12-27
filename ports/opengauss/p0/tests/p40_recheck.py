"""After p40_bench.py: alternate EU alone on an unchanged, preloaded edge set."""
import argparse
import os

from p40 import Session, require, profile, report
from p40_bench import BASE, N, window, space


def main():
    p = argparse.ArgumentParser()
    p.add_argument('eid_db')
    p.add_argument('ref_db')
    args = p.parse_args()
    dbs = dict(A=args.eid_db, B=args.ref_db)
    for mode, name in dbs.items():
        os.environ['PGDATABASE']=name
        with Session() as db:
            require(profile(db)==mode and db.one('SELECT current_database()')==name,'wrong profile')
            db.verify(BASE)
    # Distinct endpoint sets across workers. Leave all other edges untouched.
    selected = [(s,t,v) for s,t,v in BASE if (t-s)%N==4]
    rest = [(s,t,v) for s,t,v in BASE if (t-s)%N!=4]
    require(len(selected)==N,'unexpected seed')
    for iteration in range(7):
        for mode in ('AB' if iteration%2 else 'BA'):
            os.environ['PGDATABASE']=dbs[mode]
            with Session() as db:
                before = db.query('SELECT src,dst,ctid FROM pgadj_p0.edge ORDER BY src,dst')
                pairs = [(s,t,v+iteration) for s,t,v in selected]
                window(mode,'EU',4,pairs,iteration)
                after = db.query('SELECT src,dst,ctid FROM pgadj_p0.edge ORDER BY src,dst')
                require(before==after, 'unexpected movement')
                db.verify(rest+[(s,t,v+1) for s,t,v in pairs])
                if iteration==6:
                    report(mode=mode, sizes=space(db))
    report(result='PASS')


if __name__=='__main__':
    main()
