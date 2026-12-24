from workload import *
import json,psycopg2,os
from pathlib import Path
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def run(sql,params=None):
    c.execute(sql,params)
    return c.fetchall() if c.description else []
assert run("show data_directory")==[(os.environ['PGDATA'],)]
run("create extension pgadj; load 'pgadj';set statement_timeout='10s';set pgadj.enable_vm=on")
run("""create table assets(vid bigint primary key,label_id int not null,code bigint not null,
       t text,zone text,stamp bigint,unique(code,label_id));
       create table flows(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,val bigint)""")
for i,title,t in nodes:
    run("insert into assets values (%s,13,%s,%s,'WH',%s)",(i,i,title,t))
for no,(a,b,k,v) in enumerate(edges,1):
    run("insert into flows values(%s,%s,%s,%s,%s)",(no,a,b,k,v))
run('create index asset_time on assets(stamp desc) where label_id=13; create index route_cost on flows(val) where type_id=23')
run('vacuum(freeze,analyze) assets')
run('vacuum(freeze,analyze) flows')
run("""select pgadj.create_graph_index('supply','assets','flows','C32',23,'val','stamp',array['code','t','zone']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
values ('supply','Asset','{13}','code','{code,title,tick}','{code,t,stamp}','','','{}');
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name,logical_type)
values ('supply','ROUTES',23,'Asset','Asset','cost','val',''),('supply','USES',37,'Asset','Asset','cost','val','')""")
out={}
for name,a,b,cols in cases:
    entries=[]
    for cy in [a,b]:
        sel="select * from pgadj.cypher_native('supply',$cy$"+cy+"$cy$,'{k}'::text[],'{4}'::bigint[],'{}'::text[],'{}'::text[]) as x("+cols+")"
        try:
            run('set pgadj.enable_frontier_paths=off')
            control=run(sel)
            run('set pgadj.enable_frontier_paths=on')
            vals=run(sel)
            plan=run("explain(analyze,timing off,format json) "+sel)[0][0][0]['Plan']
            entries.append(dict(query=cy,answer=vals,control=control,plan=plan))
            print(name,plan['Operators'],'seed rejected',plan['Seed text rejects'],len(vals))
        except psycopg2.Error as e:
            print(name,e.pgerror[:200])
            entries.append(dict(query=cy,error=e.pgerror))
    out[name]=entries
Path('results/pg.json').write_text(json.dumps(out,indent=1))


extra={}
for k,cy,cols in semantics:
    x=dict(query=cy)
    for name in ['on','off']:
        run("set pgadj.enable_frontier_paths="+name)
        try:
            x[name]=run("select * from pgadj.cypher_native('supply',$cy$"+cy+"$cy$,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x("+cols+")")
        except psycopg2.Error as e:
            x[name]={'sqlstate':e.pgcode,'message':e.diag.message_primary}
    extra[k]=x
Path('results/pg-semantics.json').write_text(json.dumps(extra,indent=1))


# A-H are independent from the inherited executor fixtures in accept.py.
assert __debug__
from collections import defaultdict
gates=defaultdict(list)
details={}
def passed(group,label,ok):
    assert ok,(group,label)
    gates[group].append(label)
def sql(cy,cols='n bigint'):
    return ("select * from pgadj.cypher_native('supply',$cy$"+cy+
            "$cy$,'{k}'::text[],'{4}'::bigint[],'{}'::text[],'{}'::text[]) as z("+cols+")")
def trace(cmd):
    return run('explain (analyze,timing off,format json) '+cmd)[0][0][0]['Plan']
def switch(front=True,batch=True,cost=True):
    for key,val in [('frontier_paths',front),('trail_batch',batch),('graph_costs',cost)]:
        run('set pgadj.enable_'+key+'='+('on' if val else 'off'))
def compare(group,label,cy,cols='n bigint',expected=None,token=None):
    cmd=sql(cy,cols)
    switch(False,False)
    base=run(cmd)
    switch(True,False)
    middle=run(cmd)
    switch()
    trial=run(cmd)
    p=trace(cmd)
    assert base==middle==trial,(label,base,middle,trial)
    if expected is not None:assert trial==expected,(label,trial,expected)
    passed(group,label,not token or token in p['Operators'])
    details[label]=dict(query=cy,rows=len(trial),plan=p)
    return p
def reject(label,cy):
    try:run(sql(cy))
    except psycopg2.Error as e:
        passed('A',label,e.pgcode in ('22023','42601','0A000'))
    else:raise AssertionError(label)
neo=json.loads(Path('neo.json').read_text())
probes=json.loads(Path('neo-semantics.json').read_text())
for k,expected in probes.items():
    passed('A',k,json.loads(json.dumps(extra[k]['on']))==expected==json.loads(json.dumps(extra[k]['off'])))
reject('bind before empty scan','MATCH (a:Asset {code:404}) RETURN missingFunction(a)')
reject('invalid arity','MATCH (a:Asset {code:404}) RETURN floor(a,a)')
compare('A','nested null map','RETURN {a:null,b:1}={b:1,a:null} AS eq','v boolean',[(None,)])
compare('A','map keys with distinct order','UNWIND [{a:1,b:2},{b:2,a:1}] AS x RETURN count(DISTINCT x)',expected=[(1,)])
compare('A','skip only','MATCH (s:Asset) RETURN s.code AS a ORDER BY a SKIP 38',expected=[(39,),(40,)])
compare('A','skip through WITH','MATCH (s:Asset) WITH s ORDER BY s.code SKIP 3 LIMIT 5 RETURN max(s.code)',expected=[(8,)])
compare('A','empty max','MATCH (s:Asset {code:404}) RETURN max(s.code)',expected=[(None,)])
tokens=dict(order='OrderedPropertyExpand',order_and='OrderedPropertyExpand',pivot='ReverseKeyExpand',
            **{'in':'ReverseSetExpand'},range='EdgePropertyFilter',range_and='EdgePropertyFilter',
            fold='GroupedTrailCount',fold_copy='GroupedTrailCount',bound='BoundSetScan',limit='OrderedPropertyExpand')
for label,pair_ in out.items():
    assert len(pair_)==len(neo[label])==2
    for x,y in zip(pair_,neo[label]):
        assert x['query']==y['query'] and x['answer']==x['control']
        assert json.loads(json.dumps(x['answer']))==y['answer']==neo[label][0]['answer'],label
    def optimized(p):
        return p['Seed text rejects']==39 if label=='seed' else tokens[label] in p['Operators']
    passed('B',label,all(optimized(x['plan']) for x in pair_))
assert out['pivot'][0]['plan']['Pattern edges']==out['pivot'][1]['plan']['Pattern edges']==2
path='MATCH (s:Asset {code:1})-[:ROUTES]->(m)<-[:ROUTES]-(s) RETURN count(*)'
p=compare('C','parallel edges one MATCH',path,expected=[(2,)])
assert p['MATCH scopes']==1 and p['Pattern edges']==2
compare('C','comma shares trail',path.replace('->(m)<-','->(m), (m)<-'),expected=[(2,)])
p=compare('C','new MATCH resets trail',path.replace('->(m)<-','->(m) MATCH (m)<-'),expected=[(5,)])
assert p['MATCH scopes']==2
compare('C','optional empty continuation',path.replace('code:1})-','code:40}) OPTIONAL MATCH (s)-').replace('count(*)','count(m)'),expected=[(0,)])
compare('C','zero length','MATCH (s:Asset {code:40})-[:ROUTES*0..1]->(d) RETURN d.code',expected=[(40,)])
compare('C','named path length','MATCH p=(s:Asset {code:1})-[:ROUTES]->(m)-[:USES]->(d) RETURN max(length(p))',expected=[(2,)])
flat=origin+'MATCH (s)-[r:ROUTES]->(m) WHERE r.cost>108 AND s.code<8 RETURN r.cost AS n ORDER BY n'
compare('D','edge range no aggregate',flat,expected=[(i,) for i in range(111,118)],token='EdgePropertyFilter')
compare('D','carry group payload',count.replace('WITH s,count(m) AS n','WITH s,s.title AS keep,count(m) AS n').replace('RETURN s.code AS depot,n','RETURN s.code AS depot,n,keep'),
        'id bigint,n bigint,k text',token='GroupedTrailCount')
compare('D','carry live redundant count',count.replace('count(m) AS n','count(m) AS n,count(d) AS dn').replace('depot,n ORDER','depot,n,dn ORDER'),
        'id bigint,n bigint,k bigint',token='GroupedTrailCount')
compare('D','reverse set plus residual',pair.replace('d IN [a,b]','(d=a OR d=b) AND m.code > 11'),token='ReverseSetExpand')
run('set pgadj.verify_frontier_estimates=on')
p=compare('E','skew and zeros',edge.replace('< 10','< 13'),token='EdgePropertyFilter')
passed('E','diagnostic first-hop oracle',p['Verified sources']==12 and p['Verified forward edges']==19)
run('set pgadj.verify_frontier_estimates=off')
assert p['Minimum sample degree']==0 and p['Maximum sample degree']==3
assert p['Estimated forward edges']==len([x for x in edges if x[2]==23])
p=compare('E','tiny frontier',edge.replace('< 10','< 3'))
assert p['Sampled sources']==0 and 'tiny' in p['Graph decisions']
p=compare('E','inverted range',edge.replace('r.cost>108','118<r.cost'),expected=[(1,)])
assert p['Property range rows']==1 and p['Property heap fetches']==1
p=compare('F','prefer forward for broad scan',ord0.replace('LIMIT 4','LIMIT 14').replace('150','400'),'a bigint,b bigint,c bigint')
assert p['Cost rejections']==1 and 'choose=forward' in p['Graph decisions']
both=origin+'MATCH (s)-[r:ROUTES]->(m:Asset) WHERE m.tick<=150 AND r.cost>117 RETURN m.tick AS t ORDER BY t DESC LIMIT 4'
p=compare('F','three legal candidates',both,token='EdgePropertyFilter')
assert p['Frontier alternatives']==3 and p['Cost rejections']==1
p=compare('F','select order for small limit',both.replace('>117','>0').replace('LIMIT 4','LIMIT 1'),token='OrderedPropertyExpand')
assert p['Frontier alternatives']==3 and p['Plan Rows']==1
p=compare('F','literal aggregate row estimate',edge)
assert p['Plan Rows']==1 and 'AST work' in p['Graph planner']
switch()
run('set plan_cache_mode=force_generic_plan')
run('prepare generic(text) as '+sql('RETURN 1').replace('$cy$RETURN 1$cy$','$1'))
for i in [3,7]:
    assert run("execute generic('RETURN "+str(i)+"')")==[(i,)]
passed('F','runtime text', 'runtime text' in trace("execute generic('RETURN 2')")['Graph planner'])
run('reset plan_cache_mode')
repeated='MATCH (s:Asset {code:1}) WITH s UNWIND ['+','.join(map(str,range(100)))+'] AS i MATCH (s)-[r:ROUTES]->(d) RETURN i AS k,d.code AS v,r.cost AS z ORDER BY k,v,z'
p=compare('G','repeated non-count expansion',repeated,'k bigint,v bigint,z bigint')
assert p['Batch reuse hits']>0 and p['Results']==300
p=compare('G','bounded heap skip ties','MATCH (s:Asset) RETURN s.code AS k ORDER BY k DESC SKIP 4 LIMIT 8',expected=[(i,) for i in range(36,28,-1)])
assert p['TopK replacements']>0
semi='MATCH (m:Asset {code:11}),(s:Asset) WHERE (s)-[:ROUTES]->(m) RETURN s.code AS k ORDER BY k'
p=compare('G','reused membership',semi,expected=[(1,),(6,),(7,)])
assert p['Existence probes']>0
compare('G','membership residual',semi.replace('WHERE (s)','WHERE s.code < 7 AND (s)'),expected=[(1,),(6,)])
compare('G','distinct safety',count.replace('count(m)','count(DISTINCT m)'),'id bigint,n bigint')
compare('H','compound predicate',flat.replace('r.cost>108','(r.cost>108 OR r.cost<101)'))
compare('H','missing parameter value',edge.replace('108','9999'),expected=[(0,)])
compare('H','range optional preserving zero',origin+'OPTIONAL MATCH (s)-[r:ROUTES]->(m) WHERE r.cost>999 RETURN count(r)',expected=[(0,)])
Path('results/j9-gates.json').write_text(json.dumps(dict(gates=gates,details=details),indent=1))
print('J9 PASS', {k:len(v) for k,v in gates.items()})
