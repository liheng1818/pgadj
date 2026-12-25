"""Same adjacency, same change and snapshot, different projections."""
from driver import *
from statistics import median
import time
name=os.environ['FIELD_RUN']
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute("begin isolation level repeatable read")
r.execute("select count(*) from assets")
assert r.fetchone()==(10002,)
m=run("select pgadj.mutate('supply','vset',array(select generate_series(2,10001)::bigint),'t','changed')")[0][0]
assert m['changed']==m['owners']==10000 and not m['scanned_arcs']
sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(n bigint)"
q="MATCH (s:Asset {code:1})-[:USES]->(t:Asset) RETURN "
queries=[q+"sum(t.code)",q+"sum(size(t.title))"]
expected=[sum(range(2,10002))*2,2*sum(len('asset'+str(i)) for i in range(2,10002))]
plans=[]
for i,query in enumerate(queries):
    r.execute("explain (analyze,format json,timing off) "+sql,(query,))
    p=r.fetchone()[0][0]['Plan']
    plans.append([p['Vertex inline'],p['Vertex heap']])
times=[[],[]]
for j in range(14):
    for i in [j%2,1-j%2]:
        start=time.perf_counter_ns()
        r.execute(sql,(queries[i],))
        got=r.fetchall()
        times[i].append(time.perf_counter_ns()-start)
        assert got==[(expected[i],)]
r.execute('commit')
other.close()
db.close()
print('PASS',name,plans,[median(v[3:])/1e6 for v in times])
Path('results/'+name+'.json').write_text(json.dumps(dict(name=name,times=times,plans=plans,answers=expected)))
