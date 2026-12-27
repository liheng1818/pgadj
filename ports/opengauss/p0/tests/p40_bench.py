"""Paired GraphCRUD edge operations on two isolated P4-0 databases."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import math
import os
import statistics
import threading
import time

from p40 import Session, TABLES, profile, report, require

N = 512
DEGREE = 8
OPS = ('EC', 'ER', 'EU', 'ED')
BASE = [(s, (s-1+delta)%N+1, s*100+delta)
        for delta in range(1,DEGREE+1) for s in range(1,N+1)]
CLOCK = time.perf_counter_ns


def space(db):
    sizes = {}
    for tbl in TABLES:
        name = 'pgadj_p0.'+tbl
        total, indexes, main = map(int, db.query(
            f"SELECT pg_total_relation_size('{name}'),pg_indexes_size('{name}'),"
            f"pg_relation_size('{name}')")[0])
        sizes[tbl] = total
        if tbl=='edge':
            sizes.update(edge_index=indexes, edge_main=main)
    sizes['total'] = sum(sizes[k] for k in TABLES)
    return sizes


def prepare(db, mode):
    db.check_empty()
    db.nodes(N)
    # Load identical directed pairs in identical order. Commit each batch.
    for offset in range(0,len(BASE),32):
        db.query('BEGIN')
        for s,t,v in BASE[offset:offset+32]:
            db.expect('EC',s,t,[v],v)
        db.query('COMMIT')
    for table in TABLES:
        db.query('ANALYZE pgadj_p0.'+table)
    db.verify(BASE)
    report(mode=mode, phase='loaded', nodes=N, edges=len(BASE), sizes=space(db),
           version=db.one('SELECT version()'), fsync=db.one('SHOW fsync'),
           sync_commit=db.one('SHOW synchronous_commit'))


def window(mode, op, clients, pairs, iteration):
    # Each worker owns different directed pairs. No endpoint overlap
    # between workers for either thread count. No retries or pipelining.
    def run(worker):
        with Session() as db:
            db.op('ER', s=1,t=2)
            gate.wait()
            latencies=[]
            for s,t,v in pairs[worker::clients]:
                before = CLOCK()
                result = db.op(op,s=s,t=t,v=v+1 if op=='EU' else v)
                end = CLOCK()
                require(result == [v+int(op in ('EU','ED'))],f'{op} {s},{t}: {result}')
                latencies.append((end-before)/1e6)
            return end,latencies
    start = []
    gate = threading.Barrier(clients, action=lambda: start.append(CLOCK()),timeout=30)
    with ThreadPoolExecutor(max_workers=clients) as pool:
        parts = list(pool.map(run, range(clients)))
    elapsed = (max(t for t,_ in parts)-start[0])/1e9
    latencies = sorted(t for _,l in parts for t in l)
    if iteration:
        report(mode=mode,op=op,clients=clients,iteration=iteration,count=len(latencies),
               tps=round(len(latencies)/elapsed,2),mean_ms=round(statistics.mean(latencies),3),
               p99_ms=round(latencies[math.ceil(.99*len(latencies))-1],3))


def cycle(mode, db, clients, iteration):
    # Each real window creates a new pair per source. Re-read it, change its
    # value and finally delete it, leaving the base graph intact.
    delta = 32 + 8*iteration + 2*clients
    pairs = [(i+1,(i+delta)%N+1,1000000+iteration*10000+i*2) for i in range(N if iteration else 48)]
    for op in OPS:
        window(mode,op,clients,pairs,iteration)
        if op=='EC':
            before = db.query('SELECT src,dst,ctid FROM pgadj_p0.edge WHERE ts>=1000000 ORDER BY src,dst')
            require(len(before)==len(pairs), 'missing inserts')
        if op=='EU':
            after = db.query('SELECT src,dst,ctid FROM pgadj_p0.edge WHERE ts>=1000000 ORDER BY src,dst')
            require(len(after)==len(pairs), 'missing updates')
            if iteration:
                report(mode=mode, clients=clients, iteration=iteration,
                       moved=sum(x!=y for x,y in zip(before,after)), updates=len(before))
                db.verify(BASE+[(s,t,v+1) for s,t,v in pairs])
    db.verify(BASE)


def main():
    p=argparse.ArgumentParser()
    p.add_argument('eid_db')
    p.add_argument('ref_db')
    p.add_argument('--rounds', type=int, default=3)
    args=p.parse_args()
    dbs=dict(A=args.eid_db,B=args.ref_db)
    require(1<=args.rounds<=16 and args.eid_db!=args.ref_db,'two distinct databases required')
    for mode,dbname in dbs.items():
        os.environ['PGDATABASE']=dbname
        with Session() as db:
            require(profile(db)==mode and db.one('SELECT current_database()')==dbname,'wrong fixture')
            db.check_empty()
    for mode,dbname in dbs.items():
        os.environ['PGDATABASE']=dbname
        with Session() as db:
            prepare(db,mode)
    for clients in (1,4):
        for iteration in range(args.rounds+1):
            for mode in ('AB' if iteration%2 else 'BA'):
                os.environ['PGDATABASE']=dbs[mode]
                with Session() as db:
                    cycle(mode,db,clients,iteration)
                    if iteration==args.rounds:
                        report(mode=mode, phase='verified', clients=clients, sizes=space(db))
    report(result='PASS')


if __name__=='__main__':
    main()
