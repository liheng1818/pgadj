"""SF1 follow-up with matched, disjoint Comment rows, alternating engine order."""
import json,statistics,sys,time
from pathlib import Path
from load import connect

assert __debug__
tag=sys.argv[1]
assert tag in ('I1','J1','J2','I2')
db,c=connect()
def run(s,a=None):
    c.execute(s,a)
    return c.fetchall() if c.description else []
run("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout=direct;set statement_timeout='60s'")
# All four cohorts have consecutive physical IDs in the initial load.
first=run("select min(vid) from vertex where label_id=3")[0][0]
lo=first+10000*(1+['I1','J1','J2','I2'].index(tag))
rows=run("select vid,id from vertex where vid between %s and %s and label_id=3 order by vid",(lo,lo+9999))
assert len(rows)==10000
out=dict(start=lo,samples={},plans={})
sql="select * from pgadj.cypher('sfadj',%s,%s::jsonb) as t(n bigint)"
for n in [1000,10000]:
    for vector in (False,True):
        ids=[r[1] for r in rows[:n]]
        mode=('V' if vector else 'B')+str(n)
        query=("UNWIND $ids AS k MATCH (v:Comment {id:k}) SET v.creationDate="+
               ("k+$value" if vector else "$value")+" RETURN count(*)")
        times=[]
        for j in range(5):
            value=1800000000000+j
            args=(query,json.dumps(dict(ids=ids,value=value)))
            start=time.perf_counter_ns()
            changed=run(sql,args)
            dt=time.perf_counter_ns()-start
            assert changed==[(n,)],(mode,changed)
            assert run("""select count(*) from vertex where vid between %s and %s
                       and ts=%s+%s*id and (vid%%499<>0 or ctid=pgadj.vertex_tid('sfadj',vid))""",
                       (lo,lo+n-1,value,int(vector)))==[(n,)]
            times.append(dt)
        out['samples'][mode]=times
        if tag.startswith('J'):
            run('begin')
            plan=run("explain(analyze,buffers,wal,timing off,format json) "+sql,
                     (query,json.dumps(dict(ids=ids,value=value+1))))[0][0][0]
            run('rollback')
            p=plan['Plan']
            assert p['Heap write batches']==1 and p['Vector assignments']==n*vector
            out['plans'][mode]=plan
        print('PASS',tag,mode,round(statistics.median(times[2:])/1e6,3))
        Path('results/batch-'+tag+'.json').write_text(json.dumps(out))
db.close()
