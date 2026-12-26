"""Two simultaneous server-side loops. Swap backend CPU affinity every pair."""
import csv, psycopg2, threading, time, sys, os
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
phase=sys.argv[1]
N=int(sys.argv[2])
cases=dict(x.split('\t') for x in Path('cases.tsv').read_text().splitlines())
dbs=[]
for ix in range(8):
    db=psycopg2.connect(user='bench',host='127.0.0.1',port=55610+(ix%2),dbname='lb')
    db.autocommit=True
    dbs.append(db)
    with db.cursor() as c:
        c.execute("LOAD 'pgadj'")
        c.execute("set plan_cache_mode='force_custom_plan'")
        c.execute("set jit=off")
        for op,cols,ts,expected in [('ER','x bigint','x',25),('RL','x bigint,y bigint','y',310)]:
            c.execute(f"""CREATE FUNCTION pg_temp.test{op}(qry text, startat int, n int) RETURNS bigint LANGUAGE plpgsql AS $$
            DECLARE src int; acc bigint:=0; args jsonb; partial bigint;
            BEGIN
              FOR j IN 0..n-1 LOOP
                src:=1 + (((j+startat)*7919::bigint+4000)%39996);
                args:=jsonb_build_object('s',src{",'t',1+(src-1+100)%40000" if op=='ER' else ''});
                SELECT sum({ts}) INTO partial FROM pgadj.cypher('lb',qry,args) t({cols});
                IF partial IS DISTINCT FROM {expected} THEN RAISE EXCEPTION 'wrong result'; END IF;
                acc:=acc+partial;
              END LOOP;
              RETURN acc;
            END $$""")
        c.execute('set default_transaction_read_only=on')
def cpu(pid):
    vals=Path(f'/proc/{pid}/stat').read_text().rsplit(')',1)[1].split()
    return (int(vals[11])+int(vals[12]))/os.sysconf('SC_CLK_TCK')
def one(ix,op,k,n,gate):
    db=dbs[ix]
    worker=ix//2
    ix=ix%2
    pid=db.get_backend_pid()
    core=(ix+k)%2
    os.sched_setaffinity(pid,{3*core+x for x in range(3)})
    with db.cursor() as c:
        gate.wait(timeout=10)
        first=cpu(pid)
        start=time.perf_counter()
        c.execute(f"select pg_temp.test{op}(%s,%s,%s)",(cases[op],(k+2)*2701+worker*7103,n))
        value=c.fetchone()[0]
        elapsed=time.perf_counter()-start
        used=cpu(pid)-first
        assert value==n*(25 if op=='ER' else 310)
        ver='old' if phase=='aa' or (ix==0)==(phase=='own') else 'new'
        return phase,'ab'[ix],ver,op,k,core,worker,n,round(elapsed*1e6/n,3),round(used*1e6/n,3)
with open(phase+'-inside4.csv','w') as f,ThreadPoolExecutor(8) as th:
    w=csv.writer(f);w.writerow('phase store version op pair core_group worker requests wall_us cpu_us'.split())
    for k in range(-1,N):
        for op in ['RL']:
            gate=threading.Barrier(8)
            pair=[th.submit(one,i,op,k,1000 if k>=0 else 300,gate) for i in range(8)]
            for x in pair:w.writerow(x.result())
            f.flush()
for db in dbs:db.close()
