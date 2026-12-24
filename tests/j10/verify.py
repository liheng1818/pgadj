from supply import *
from probes import qs
out={}
for key,kind,cy,cols in qs:
    sel="select * from pgadj.cypher_native('supply',$cy$"+cy+"$cy$,'{k}'::text[],'{4}'::bigint[],'{}'::text[],'{}'::text[]) as x("+cols+")"
    obj=out[key]=dict(query=cy,kind=kind,cols=cols)
    for flag in ['on','off']:
        run('set pgadj.enable_frontier_paths='+flag+';set pgadj.enable_trail_batch='+flag)
        try:
            vals=run(sel)
            plan=run("explain(analyze,timing off,format json) "+sel)[0][0][0]['Plan']
            obj[flag]=dict(rows=vals,plan=plan)
        except psycopg2.Error as e:
            obj[flag]=dict(error=e.diag.message_primary,code=e.pgcode)
    print(key, obj['on'].get('error') or str(obj['on']['rows'])[:60],flush=True)
    Path('results/review.json').write_text(json.dumps(out,indent=1))

ref=json.loads(Path('review-neo.json').read_text())
observed=json.loads(Path('results/review.json').read_text())
defer=set()
assert len(observed)==len(ref)==64
for k,case in observed.items():
    assert case['query']==ref[k]['query']
    for flag in ['on','off']:
        v=case[flag]
        if k in defer or 'rows' not in ref[k]:
            assert 'error' in v,(k,flag,v)
        else:
            assert v.get('rows')==ref[k]['rows'],(k,flag,v.get('rows'),ref[k]['rows'])
            assert 'output=' in v['plan']['Graph decisions']
for key,op in [('reverse_','ReverseKeyExpand'),('edge_unneeded','EdgePropertyFilter'),
               ('bound_extra','BoundSetScan'),('fold_','GroupedTrailCount')]:
    for k,item in observed.items():
        if k.startswith(key):assert op in item['on']['plan']['Operators'],k
print('J10 A-D',64-len(defer),'equivalent',len(defer),'unsupported')
run("set pgadj.enable_frontier_paths=on;set pgadj.enable_trail_batch=on")
import time,statistics,random
extra={}
def sql(cy,cols="v bigint"):
    return "select * from pgadj.cypher_native('supply',$cy$"+cy+"$cy$,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as z("+cols+")"
def explain(cmd):return run('explain (analyze,timing off,format json) '+cmd)[0][0][0]['Plan']
def paired(k,cy,options,cols='v bigint',ordered=False):
    cmd=sql(cy,cols)
    item=extra[k]=dict(query=cy)
    def enable(val):
        run(';'.join('set pgadj.enable_'+opt+'='+val for opt in options))
    for v in ('off','on'):
        enable(v)
        ans=run(cmd)
        item[v]=dict(rows=ans if ordered else sorted(ans,key=repr),plan=explain(cmd),times=[])
    assert item['on']['rows']==item['off']['rows'],k
    for i in range(12):
        for v in (['on','off'] if i%2 else ['off','on']):
            enable(v)
            start=time.perf_counter_ns();run(cmd);dt=(time.perf_counter_ns()-start)/1e6
            if i>=3:item[v]['times'].append(dt)
    for v in ('off','on'):item[v]['median']=statistics.median(item[v]['times'])
    enable('on')
    return item['on']['plan'],item['on']['rows']
for k in ('reverse_where','edge_unneeded','bound_extra','fold_and'):
    paired(k,observed[k]['query'],['frontier_paths'],observed[k]['cols'])
for k,cy,n in [('scope_distinct','MATCH (s:Asset) WITH DISTINCT s.title AS x RETURN count(*)',40),
               ('scope_group','MATCH (s:Asset) WITH s.title AS x,count(*) AS a RETURN count(*)',40),
               ('scope_sort','MATCH (s:Asset) WITH s.code AS k,s.title AS x ORDER BY x LIMIT 1 RETURN k',1),
               ('scope_alias','MATCH p=(s:Asset {code:1})-[:ROUTES]->(m) WITH relationships(p) AS a UNWIND a AS b RETURN sum(b.cost)',319)]:
    assert run(sql(cy))==[(n,)],k
    extra[k]=dict(query=cy,plan=explain(sql(cy)))
prefix='MATCH p=allShortestPaths((s:Asset {code:1})-[:ROUTES|USES*1..5]->(d:Asset {code:21})) '
for k,cy,n in [
    ('directed',prefix+'RETURN length(p)',2),
    ('undirected',prefix.replace(']->',']-')+'RETURN length(p)',2),
    ('costs',prefix+'RETURN reduce(x=0,r IN relationships(p) | x+r.cost)',2),
    ('one',prefix.replace('allShortestPaths','shortestPath')+'RETURN length(p)',1),
    ('none',prefix.replace('code:21','code:40')+'RETURN length(p)',0),
    ('limit',prefix.replace('1..5','1..1')+'RETURN length(p)',0),
    ('reverse',prefix.replace('1})-','21})<-').replace(']->(d:Asset {code:21}',']-(d:Asset {code:1}')+'RETURN length(p)',2),
    ('targets','MATCH (s:Asset {code:1}),(d:Asset) WHERE d.code IN [21,22] WITH s,d MATCH p=shortestPath((s)-[:ROUTES|USES*1..5]->(d)) RETURN length(p)',2)]:
    p,a=paired('bfs_'+k,cy,['bidirectional'])
    assert len(a)==n,(k,a)
    if k=='targets':assert p['BFS reuses']==1 and p['Bidirectional searches']==0,p
    else:assert p['Bidirectional searches']==1,p
    if k=='one':assert p['Distance answers']==1
for k,cy in [
    ('parallel','MATCH (s:Asset {code:1}) WITH s MATCH (s)-[:ROUTES]->(x) MATCH (s)-[:ROUTES]->(y) RETURN count(*),count(x),count(y)'),
    ('empty','MATCH (s:Asset {code:40}) WITH s MATCH (s)-[:ROUTES]->(x) MATCH (s)-[:ROUTES]->(y) RETURN count(*),count(x),count(y)'),
    ('disjoint','MATCH (s:Asset) WITH s MATCH (s)<-[:ROUTES]-(x),(s)-[:USES]->(y) RETURN count(*),count(x),count(y)'),
    ('same_type','MATCH (s:Asset {code:1}) WITH s MATCH (s)-[:ROUTES]->(x),(s)-[:ROUTES]->(y) RETURN count(*),count(x),count(y)')]:
    p,a=paired('factor_'+k,cy,['factor'],'a bigint,b bigint,c bigint')
    assert bool(p['Factorized inputs'])==(k!='same_type'),(k,p)
    if k!='disjoint':assert a==[({'empty':0,'parallel':9,'same_type':6}[k],)*3]
cy='MATCH (s:Asset) WITH s ORDER BY s.code DESC RETURN s.title,s.title AS dup,s.tick,s.code'
p,a=paired('tid',cy,['batch_tid'],'a text,b text,c bigint,d bigint',True)
assert p['TID keys']==p['Shared expressions']==len(a)==40 and a[0][-1]==40
Path('results/extra.json').write_text(json.dumps(extra,indent=1))
print('J10 extra checks PASS',len(extra))
# A connected, two-arm search. The same graph in two orders must yield the
# same multiset, with fresh parameters and no cached scan-local pointers.
queries=['MATCH (s:Asset)-[:ROUTES]->(m:Asset),(m)-[:USES]->(d:Asset {code:21}) RETURN count(*)',
'MATCH (m:Asset)-[:USES]->(d:Asset {code:21}),(s:Asset)-[:ROUTES]->(m) RETURN count(*)']
for i,cy in enumerate(queries):
    p,a=paired('order_'+str(i),cy,['pattern_search'])
    assert a==[(14,)] and p['Pattern plan hits']==1,p
    if not i:assert p['Patterns reordered']==1
cy='MATCH (s:Asset {code:40})'+'-[:ROUTES]->()'*9+' RETURN count(*)'
p,a=paired('budget',cy,['pattern_search'])
assert p['Pattern budget skips']==1 and a==[(0,)]
cmd=sql(queries[0].replace('code:21','code:$target')).replace("'{}'::text[],'{}'::bigint[]","'{target}'::text[],array[$1]::bigint[]")
run("set plan_cache_mode=force_generic_plan")
run('prepare keyed(bigint) as '+cmd)
def key(t):return 'execute keyed('+str(t)+')'
for t in (21,22,23,40,21):
    ans=run(key(t))
    expect=run("select count(*) from flows a join flows b on a.dst=b.src where a.type_id=23 and b.type_id=37 and b.dst="+str(t))
    assert ans==expect,(t,ans,expect)
    p=explain(key(t))
    assert p['Pattern plan hits']==1
    extra['key_'+str(t)]=dict(rows=ans,plan=p)
run("create index fresh_index on assets(t)")
p=explain(key(21))
assert p['Pattern plan hits']==0 and p['Stale orders']==1 and p['Orders costed']>0,p
extra['ddl']=dict(plan=p)
assert run(key(21))==[(14,)]
run("create temporary table vm as table pgadj.vertex_model;create temporary table em as table pgadj.edge_model")
before=run("select generation from pgadj.registry")
run("select pgadj.rebuild_graph('supply')")
after=run("select generation from pgadj.registry")
assert before!=after
run("insert into pgadj.vertex_model overriding system value select * from vm on conflict do nothing;insert into pgadj.edge_model overriding system value select * from em on conflict do nothing")
p=explain(key(21))
assert p['Pattern plan hits']==0 and p['Stale orders']==1,p
assert run(key(21))==[(14,)]
extra['generation']=dict(before=before,after=after,plan=p)
Path('results/extra.json').write_text(json.dumps(extra,indent=1))
print('J10 through G PASS',len(extra))
run("""insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
values ('supply','PhysicalItem','{13,17}','code','{code,title}','{code,t}','','','{}')""")
cy="MATCH (s:PhysicalItem {code:1})-[:ROUTES]->(m:Asset)-[:USES]->(d:Asset) RETURN count(*)"
p,a=paired('composite',cy,['pattern_search'])
assert p['Seed heap rows']==1 and p['Vertex index seeks']==1 and a==[(3,)],(p,a)
cy="MATCH (s:Asset) WITH s ORDER BY s.code DESC RETURN s.active,size(s.descr),s.descr IS NULL,s.descr"
p,a=paired('tid_mixed',cy,['batch_tid'],'a boolean,b bigint,c boolean,d text',True)
assert p['TID keys']==40 and a==run("select flag,length(detail),detail is null,detail from assets order by code desc")
for mode in ('on','off'):
    for row in extra['tid_mixed'][mode]['rows']:
        assert (row[3] is None)==row[2]
    extra['tid_mixed'][mode]['rows']=[r[:3] for r in extra['tid_mixed'][mode]['rows']]
for k,cy,expected in [
    ('union_distinct',"RETURN 1 AS a UNION RETURN 1 AS a",[(1,)]),
    ('union_nested',"RETURN 1 AS a UNION ALL RETURN 2 AS a UNION ALL RETURN 3 AS a",[(1,),(2,),(3,)]),
    ('independent_call',"CALL { MATCH (m:Asset) RETURN m.code AS a ORDER BY a LIMIT 2 } RETURN sum(a)",[(3,)]),
    ('map_optional',"MATCH (s:Asset {code:1}) OPTIONAL MATCH (s)-[:ROUTES {cost:500}]->(t) RETURN count(t)",[(0,)]),
    ('wild_dir',"MATCH (s:Asset {code:11})--(t) RETURN count(*)",[(5,)])]:
    a=run(sql(cy))
    assert a==expected,(k,a)
    extra[k]=dict(query=cy,rows=a,plan=explain(sql(cy)))
Path('results/extra.json').write_text(json.dumps(extra,indent=1))
print('J10 through H PASS',len(extra))
