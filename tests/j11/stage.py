"""Non-SNB graph, independent reachability and externally visible duplicates."""
import workload
workload.edges.extend([(21,1,37,86),(22,22,37,87)])
from supply import *
assert __debug__
run("set work_mem='32MB'")
def pair(q,flag,expected,counter,hit=True,cols='n bigint'):
    sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x("+cols+")"
    for mode in ('off','on'):
        run('set pgadj.enable_'+flag+'='+mode)
        got=run(sql,(q,))
        p=run('explain (analyze,format json) '+sql,(q,))[0][0][0]['Plan']
        assert got==expected,(q,got,expected)
        assert (p[counter]>0)==(mode=='on' and hit),(q,p['Operators'],counter,p[counter])
    print('PASS',flag,p[counter],q[:40])
t='s.code=k AND t.code=11'
for cond,enabled,expect in [(t,True,[2,2,0,0]),('('+t+') OR ('+t+')',True,[2,2,0,0]),(t+" AND s.title='asset1'",False,[2,2,0,0])]:
    pair('UNWIND [1,1,2,40] AS k RETURN size([(s:Asset)-[:ROUTES]->(t:Asset) WHERE '+cond+' | 1]) AS n',
         'correlate',[(x,) for x in expect],'Correlated source hits',enabled)
def reachable(start):
    seen={start};todo=[start]
    while todo:
        v=todo.pop()
        for a,b,k,_ in edges:
            if v==a and b not in seen:
                seen.add(b);todo.append(b)
    return seen
for op in ['OR','AND']:
    cond="s.title='asset40' "+op+" d.title='asset21'"
    pred=any if op=='OR' else all
    want=[(i,) for i,_,_ in nodes if pred([i==40,21 in reachable(i)])]
    q='MATCH (s:Asset)-[:ROUTES|USES*0..]->(d:Asset) WHERE '+cond+' WITH collect(s.code) AS ks MATCH (m:Asset) WHERE m.code IN ks RETURN m.code AS id ORDER BY id'
    pair(q,'reach_sets',want,'Reachability states')
q='MATCH (s:Asset)-[:ROUTES*0..]->(d:Asset) WITH collect(s.code) AS ks RETURN size(ks) AS n'
pair(q,'reach_sets',[(40+19,)],'Reachability states',False)
pair('MATCH (s:Asset)-[:ROUTES]->(d:Asset) RETURN d.active=true AS truth','predicate_cache',
    [(None if b%3==0 else bool(b%2),) for a,b,k,_ in sorted(edges) if k==23],
    'Predicate reuse',cols='truth boolean')
pair('RETURN single(x IN [false,null] WHERE x),none(x IN [] WHERE x),[1,2,3,4][-3..-1]',
     'reach_sets',[(None,True,[2,3])],'Reachability states',False,'x boolean,y boolean,z bigint[]')
# The destination changes while the source stays fixed. Sharing is valid
# only for the multiplicities of complete trails, never for an entire list.
def witness(x,y):
    return sum(1 for a,b,k,_ in edges if a==x and k==23
               for c,d,j,_ in edges if b==c and j==37 and d==y)
sequence=[(1,21),(1,22),(1,23),(2,21),(2,22),(3,21),(1,21),(40,99)]
rows=','.join('[%d,%d]'%v for v in sequence)
q=('UNWIND ['+rows+'] AS kv WITH kv[0] AS k,kv[1] AS v '
   'RETURN size([(s:Asset)-[:ROUTES]->(m)-[:USES]->(t:Asset) WHERE s.code=k AND t.code=v | 1])')
pair(q,'correlate',[(witness(x,y),) for x,y in sequence],'Correlated source hits')
pair(q.replace('| 1]','| t.code]'),'correlate',[(witness(x,y),) for x,y in sequence],
     'Correlated source hits',False)
# Observe both size and membership. The traversal must preserve multiplicity.
q=('MATCH (s:Asset)-[:ROUTES*0..]->(d:Asset) WITH collect(s.code) AS ks '
   'MATCH (m:Asset) WHERE m.code IN ks RETURN m.code AS id,size(ks) AS n ORDER BY id')
pair(q,'reach_sets',[(i,59) for i,_,_ in nodes],'Reachability states',False,'id bigint,n bigint')
for key in [1,2,6,13,22,23,39]:
    for direction in ['out','in']:
        done={key}
        while True:
            old=len(done)
            for a,b,_,_ in edges:
                if direction=='in':a,b=b,a
                if b in done:done.add(a)
            if len(done)==old:break
        pat='-[:ROUTES|USES*0..]->' if direction=='out' else '<-[:ROUTES|USES*0..]-'
        q=(f"MATCH (s:Asset){pat}(d:Asset) WHERE d.title='asset{key}' WITH collect(s.code) AS ks "
            "MATCH (m:Asset) WHERE m.code IN ks RETURN m.code AS id ORDER BY id")
        pair(q,'reach_sets',[(i,) for i in sorted(done)],'Reachability states')
run("set work_mem='128kB'")
pair(q,'reach_sets',[(i,) for i in sorted(done)],'Reachability states',False)
db.close()
