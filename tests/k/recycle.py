"""Keep topology, query, results and VM state fixed, vary version coverage."""
from driver import *
import statistics,time
run("set statement_timeout='90s'")
q="MATCH (s:Asset {code:1})-[:USES]->(t:Asset)-[:ROUTES]->(u:Asset) RETURN count(*)"
sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(n bigint)"
data={}
def sample(name):
    for t in ('assets','flows','pgadj.slot_history'):
        run('vacuum (analyze) '+t)
    out=[]
    for i in range(14):
        begin=time.perf_counter_ns()
        rows=run(sql,(q,))
        out.append(time.perf_counter_ns()-begin)
        assert rows==[(20000,)],rows
    data[name]=out
    print('PASS',name,statistics.median(out[3:])/1e6)
sample('base')
lo=2
for cnt in (100,1000,10000):
    hi=cnt+1
    a=run("select pgadj.mutate('supply','vset',array(select generate_series(%s,%s)::bigint),'t','changed')",(lo,hi))[0][0]
    assert a['changed']==a['owners']==hi-lo+1,a
    assert run('select count(*) from pgadj.slot_history')==[(cnt,)]
    sample(str(cnt))
    lo=hi+1
run("select pgadj.compact('supply')")
assert run('select count(*) from pgadj.slot_history')==[(0,)]
sample('compact')
Path('results/cost.json').write_text(json.dumps(data))
db.close()
