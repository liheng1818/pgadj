"""Same graph and query as K. Measure both dirty and vacuumed paths."""
from driver import *
from statistics import median
import time
run("set statement_timeout='90s';set pgadj.enable_vm=on")
run_id=os.environ['L_RUN']
old=run_id.startswith('K')
sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(n bigint)"
q="MATCH (s:Asset {code:1})-[:USES]->(t:Asset)"
queries=[q+"-[:ROUTES]->(u:Asset) RETURN count(*)",q+" RETURN sum(size(t.title))"]
data={}
def sample(label,n):
    count=run('select count(*) from pgadj.slot_history')[0][0]
    assert count==(0 if not old or label=='compact' else n)
    expected=[20000,2*sum(len('changed' if i<=n+1 else 'asset'+str(i)) for i in range(2,10002))]
    plans=[]
    for query in queries:
        p=run("explain (analyze,format json,timing off) "+sql,(query,))[0][0][0]['Plan']
        plans.append({k:p[k] for k in ('Vertex inline','Vertex heap','Operators','Results')})
    times=[[],[]]
    for j in range(14):
        for i in [j%2,1-j%2]:
            t=time.perf_counter_ns()
            result=run(sql,(queries[i],))
            times[i].append(time.perf_counter_ns()-t)
            assert result==[(expected[i],)],(i,result,expected[i])
    size=run("""select pg_relation_size(node),pg_relation_size(vi),pg_total_relation_size('pgadj.slot_history'),
               pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry""")[0]
    data[label]=dict(times=times,plans=plans,size=size,topology_rows=count,answers=expected)
    if not old and n and label!='compact':
        actual=run("select count(*) from generate_series(%s,%s) i where (pgadj.node('supply',i)->>'cover_invalid')::boolean",(n-18,n+1))[0][0]
        assert actual==(20 if label.startswith('pre') else 0),(label,actual)
    print('PASS',run_id,label,*[round(median(v[3:])/1e6,3) for v in times],plans[1]['Vertex inline'],plans[1]['Vertex heap'])
def vacuum():
    for t in ('assets','flows','pgadj.slot_history'):
        run('vacuum (index_cleanup on,analyze) '+t)
vacuum()
sample('base',0)
lo=2
for cnt in (100,1000,10000):
    hi=cnt+1
    t=time.perf_counter_ns()
    a=run("select pgadj.mutate('supply','vset',array(select generate_series(%s,%s)::bigint),'t','changed')",(lo,hi))[0][0]
    ns=time.perf_counter_ns()-t
    assert a['changed']==a['owners']==hi-lo+1,a
    sample('pre'+str(cnt),cnt)
    data['pre'+str(cnt)]['mutation_ns']=ns
    vacuum()
    sample('post'+str(cnt),cnt)
    lo=hi+1
run("select pgadj.compact('supply')")
vacuum()
sample('compact',10000)
Path('results/'+run_id+'.json').write_text(json.dumps(data))
db.close()
