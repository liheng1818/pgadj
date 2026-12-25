"""Extra SF1 gate. Use real, disjoint Person -> KNOWS -> Person paths and one hot pair."""
from concurrent.futures import ThreadPoolExecutor
import json,os,statistics,threading,time
from pathlib import Path
assert __debug__
unified=os.environ.get('PGADJ_UNIFIED_REPLAY','')
assert unified in ('','I','J')
if unified:
    from load import connect
else:
    from load_core import connect
db,c=connect()
c.execute("load 'pgadj';set statement_timeout='45s'")
c.execute("""select a.id,b.id,e.eid,e.src,e.dst from e
join vertex a on a.vid=e.src join vertex b on b.vid=e.dst
where eid between 1 and 4096 and e.type_id=1 and b.ts is not null and e.ts is not null order by eid""")
seen=set()
pairs=[]
for a,b,k,x,y in c.fetchall():
    if x not in seen and y not in seen and x!=y:
        seen.update((x,y))
        pairs.append((a,b,k,x,y))
        if len(pairs)==16:break
assert len(pairs)==16
query="""MATCH (a:Person {id:$a})-[r:KNOWS]->(b:Person {id:$b})
    WITH r,b SET b.creationDate=b.creationDate+1, r.creationDate=r.creationDate+1
    RETURN b.creationDate,r.creationDate"""
def check(pair):
    a,b,k,x,y=pair
    c.execute("""select v.ts,e.ts,v.ctid=pgadj.vertex_tid('sfadj',v.vid),e.ctid=adj.visible_tid
       from pgadj.expand('sfadj',%s,'OUT',1) adj join e on e.eid=adj.eid
       join vertex v on v.vid=e.dst where adj.neighbor=%s and e.eid=%s""",(x,y,k))
    v,t,u,w=c.fetchone()
    assert u and w
    return v,t
def job(i,n,hot,gate):
    pair=pairs[0 if hot else i]
    a,b,k,x,y=pair
    conn,z=connect()
    z.execute("load 'pgadj';set statement_timeout='45s';set lock_timeout='15s';set pgadj.enable_vm=on;set pgadj.dense_layout='direct'")
    sql="select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)"
    if unified:
        sql="select * from pgadj.cypher('sfadj',%s,%s::jsonb) as t(v bigint,e bigint)"
    args=(query,json.dumps(dict(a=a,b=b)))
    def update():
        t=time.perf_counter_ns()
        z.execute(sql,args)
        row=z.fetchone()
        dt=time.perf_counter_ns()-t
        if unified:
            assert len(row)==2 and z.fetchone() is None
            return (dt,*row)
        assert row[:5]==(0,0,0,0,2) and len(row[5])==1,row
        return (dt,*row[5][0])
    update()
    gate.wait(timeout=50)
    start=time.perf_counter_ns()
    times=[update() for _ in range(n)]
    end=time.perf_counter_ns()
    conn.close()
    return start,end,times
def trial(workers,n,hot):
    gate=threading.Barrier(workers)
    inputs=pairs[:1 if hot else workers]
    before=list(map(check,inputs))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        futures=[pool.submit(job,i,n,hot,gate) for i in range(workers)]
        data=[f.result() for f in futures]
    after=list(map(check,inputs))
    delta=(n+1)*(workers if hot else 1)
    assert after==[(a+delta,b+delta) for a,b in before],(before,after,delta)
    elapsed=max(d[1] for d in data)-min(d[0] for d in data)
    samples=[d for _,_,ds in data for d in ds]
    if hot:assert len(set(x[1] for x in samples))==len(samples)
    print('PASS traversal writes',workers,n,hot,'TPS',round(n*workers*1e9/elapsed),'p95',round(sorted(x[0] for x in samples)[(len(samples)*95-1)//100]/1e6,3))
    return dict(workers=workers,n=n,hot=hot,before=before,after=after,elapsed=elapsed,samples=samples)
out=dict(query=query,pairs=pairs,runs=[])
for workers,n,hot in [(1,60,False),(4,50,False),(16,40,False),(16,15,True)]:
    out['runs'].append(trial(workers,n,hot))
    path=f'results/complex-{unified}.json' if unified else 'results/complex.json'
    Path(path).write_text(json.dumps(out))
db.close()
