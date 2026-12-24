"""PG18 production extension. The independent oracle uses only heap data."""
from accept import rows,val,events,root,note,reject
import random,json,collections
rows("""create extension pgadj;
create table v(vid bigint primary key,label_id int not null,name text) with(autovacuum_enabled=false,fillfactor=75);
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint)
 with(autovacuum_enabled=false);
insert into v select i,1,'p'||i from generate_series(1,800)i where i<>799;
insert into e select i,1,i,1,i from generate_series(2,101)i;
insert into e select i,2,i,1,i from generate_series(201,500)i;
insert into e values (900,401,501,1,7),(901,301,502,1,7),(902,501,503,1,7),
 (903,501,501,1,8),(904,401,501,1,8),(905,501,1,2,1),(906,504,301,1,6);
set work_mem='8MB';set pgadj.enable_vm=on""")
rng=random.Random(177)
rows("insert into e values "+','.join(f"({1000+i},{rng.randrange(520,740)},{rng.randrange(520,740)},{rng.randint(1,3)},1)" for i in range(1450)))
for h in ['v','e']:rows('vacuum (analyze) '+h)
rows("update v set name='moved' where vid=501;update e set ts=-9 where eid=900")
edges=rows("select src,dst,type_id from e")
def build(fmt):val("select pgadj.create_graph_index('g','v','e',%s,1,'ts')",(fmt,))
def drop():rows("select pgadj.drop_graph_index('g')")
def last():return val('select pgadj.last_scan()')
def ref(s,depth,way,t,targets,k):
    adj=collections.defaultdict(list)
    for u,v,z in edges:
        if t is not None and t!=z:continue
        if way!='IN':adj[u].append(v)
        if way!='OUT':adj[v].append(u)
    seen={s};layer={s};result=[]
    for d in range(1,depth+1):
        layer={v for u in layer for v in adj[u]}-seen
        if not layer:break
        seen|=layer
        result.extend((v,d) for v in sorted(layer.intersection(targets)))
        if len(result)>=k:break
    return result
def check(s,depth,way,t,targets,k,mode='auto'):
    expected=ref(s,depth,way,t,targets,k)
    args=[s,depth,way,t,targets,k]
    extra='' if mode is None else ',%s'
    if mode is not None:args.append(mode)
    got=rows("select * from pgadj.bfs_candidates('g',%s,%s,%s,%s,%s::bigint[],%s"+extra+") order by distance,neighbor",args)
    assert got==expected,(args,got[:10],expected[:10])
    return last()
for fmt in ['C32','W64']:
    build(fmt)
    for enabled in ('on','off'):
        rows('set pgadj.enable_vm='+enabled)
        targets=[1,501,501,502,503,504,799,855]
        a=check(1,3,'OUT',1,targets,1)
        b=check(1,3,'OUT',1,targets,1,'forward')
        assert a['meet_used'] and a['reverse_hits']==2 and a['reverse_probes']==4
        assert a['reverse_edges']>0 and b['reverse_edges']==0 and b['rows']==2
        if enabled=='off':assert a['vertex_heap']>0 and a['edge_heap']>0
        note('G7-A1',layout=fmt,vm=enabled,reverse=a['reverse_edges'],hits=a['reverse_hits'],duplicate_and_hole=True)
    rows('set pgadj.enable_vm=on')
    assert not check(1,3,'OUT',1,[2,3,4,501],1)['meet_used']
    assert check(1,3,'OUT',1,[501,502,503],1,'meet')['rows']==2
    assert check(1,4,'OUT',1,[501,502,503],1,'meet')['rows']==2
    assert check(1,3,'BOTH',None,[],5)['rows']==0
    assert check(1,3,'OUT',1,[501],1)['meet_used']
    assert not check(1,3,'OUT',1,[501]*25000,1)['meet_used']
    note('G7-A2',fmt=fmt,early_stop=True,ties=True,duplicate_budget=True)
    for i in range(60):
        arg=(rng.randrange(520,740),rng.randrange(1,7),['IN','BOTH','OUT'][i%3],[None,1,2,3][i%4],
            [rng.randrange(520,740) for _ in range(1+i%32)],1+i%17)
        for mode in ('forward','meet','auto'):check(*arg,mode=mode)
    note('G7-A3',fmt=fmt,randomized_oracle=180)
    drop()
build('C32')
reject('G7-A4',"select * from pgadj.bfs_candidates('g',1,3,'OUT',1,array[501]::bigint[],1,'bad')",['55000'])
reject('G7-A4',"select * from pgadj.bfs_candidates('g',1,3,'OUT',1,array[501]::bigint[],1,null)",['55000'])
def plan(q):
    return val('explain (analyze,verbose,format json,timing off,buffers) '+q)[0]['Plan']
def walk(p):
    yield p
    for z in p.get('Plans',[]):yield from walk(z)
def custom(p):return [z for z in walk(p) if z['Node Type']=='Custom Scan']
call="pgadj.bfs_candidates('g',1,3,'OUT',1,array[501,502,503]::bigint[],1)"
q='select * from '+call
a=plan(q)
print('first custom plan',a)
assert len(custom(a))==1 and a['Traversal']=='Forward + reverse' and a['Reverse hits']==2
assert rows(q+' order by neighbor')==[(501,3),(502,3)]
assert rows('select distance*7,neighbor+1 from '+call+' where neighbor=502')==[(21,503)]
assert val('select count(*) from '+call)==2
note('G7-B1',cost=a['Adaptive cost'],forward=a['Forward cost'],rows=a['Plan Rows'],probes=a['Reverse probes'])
assert not custom(plan(q+' with ordinality'))
assert not custom(plan(q.replace("1,3,'OUT'","1,1,'OUT'")))
arr=','.join(map(str,range(201,401)))
assert not custom(plan(q.replace('501,502,503',arr)))
rows('set pgadj.enable_candidate_path=off')
assert not custom(plan(q)) and rows(q+' order by neighbor')==[(501,3),(502,3)]
rows('set pgadj.enable_candidate_path=on;set pgadj.candidate_fanout=2')
assert not custom(plan(q))
rows('reset pgadj.candidate_fanout')
note('G7-B2',large_array=True,fanout=True,ordinality=True,disabled=True)
q2="""with a as materialized (select vid from v where vid in (501,502,503))
select b.neighbor,b.distance from pgadj.bfs_candidates('g',(select vid from v where vid=1),3,'OUT',1,
array(select vid from a),1) b join a on a.vid=b.neighbor order by 1"""
assert rows(q2)==[(501,3),(502,3)]
z=custom(plan(q2));assert len(z)==1 and z[0]['Reverse hits']==2
rows("set plan_cache_mode=force_generic_plan;prepare c(bigint,bigint[]) as select * from pgadj.bfs_candidates('g',$1,3,'OUT',1,$2,1) order by 1")
for u,arr in [(1,[501]),(2,[501,502]),(1,[]),(1,[202,501]),(1,[502,503])]:
    assert rows("execute c(%s,%s::bigint[])",(u,arr))==ref(u,3,'OUT',1,arr,1)
assert custom(plan('execute c(1,array[501,502]::bigint[])'))
rows('deallocate c;reset plan_cache_mode')
note('G7-B3',initplan=True,cte=True,reusable=True)
q3="select t.u,x.* from (values(1),(2))t(u) cross join lateral pgadj.bfs_candidates('g',t.u,3,'OUT',1,array[501,502]::bigint[],1) x order by 1,2"
assert not custom(plan(q3)) and len(rows(q3))==4
rows('set enable_material=off;set enable_hashjoin=off;set enable_mergejoin=off')
assert len(rows('select x.* from (values(1),(2),(3))t(v) cross join '+call+' x'))==6
rows('reset enable_material;reset enable_hashjoin;reset enable_mergejoin')
note('G7-B4',correlated_fallback=True,repeated_scan=True)
# Exercise path choice on natural heap arrays, with and without VM shortcuts.
for vm in ['on','off']:
    rows('set pgadj.enable_vm='+vm)
    for i in range(42):
        check(rng.randrange(520,740),2+i%4,['IN','OUT','BOTH'][i%3],[1,2,3,None][i%4],
              [rng.randrange(520,740) for j in range(1+i%18)],1+i%11,None)
    note('G7-C1',vm=vm,planned_oracle=42)
rows("set pgadj.enable_vm=on; begin isolation level repeatable read")
assert rows(q+' order by 1')==[(501,3),(502,3)]
rows('commit; begin isolation level serializable')
reject('G7-C2',q,['0A000'])
rows('rollback')
rows('begin')
rows('declare c scroll cursor for '+q+' order by 1')
assert rows('fetch all from c')==[(501,3),(502,3)]
assert rows('fetch backward all from c')==[(502,3),(501,3)]
rows('close c;commit')
note('G7-C3',scroll=True)
# Same plan may stop at depth one, fall back on a tiny penultimate layer,
# or reverse at depth three. Do not let the first invocation pin a decision.
rows("set plan_cache_mode=force_generic_plan;prepare mix(bigint,bigint[]) as select * from pgadj.bfs_candidates('g',$1,3,'OUT',1,$2,1)")
paths=[]
for u,z in [(1,[501]),(1,[2,501]),(504,[502]),(1,[501,502]),(1,[504])]:
    a=custom(plan('execute mix(%s,array[%s]::bigint[])'%(u,','.join(map(str,z)))))[0]
    paths.append((a['Traversal'],a['Last depth']))
assert paths[0][0]==paths[3][0]=='Forward + reverse' and paths[1][1]==1 and paths[2][0]=='Forward'
rows('deallocate mix;reset plan_cache_mode')
note('G7-C4',reuse=paths)
# Unrelated SRFs with the same unqualified name must keep their own plan.
rows("""create function public.bfs_candidates(text,bigint,int,text,int,bigint[],int)
returns table(neighbor bigint,distance int) language sql volatile as 'select 123::bigint,7'""")
other=q.replace('pgadj.','public.')
assert rows(other)==[(123,7)] and not custom(plan(other))
note('G7-C5',unrelated=True)
# A generic array cardinality prior may guide the adaptive path, but
# must not reduce the number of result rows seen by downstream joins.
prior=int(val("select prorows from pg_proc where oid='pgadj.bfs_candidates(text,bigint,integer,text,integer,bigint[],integer)'::regprocedure"))
init=custom(plan(q2))[0]
assert init['Plan Rows']==prior and init['Estimated targets']==10
note('G7-D1',initplan_rows=init['Plan Rows'],planning_prior=init['Estimated targets'])
rows("set plan_cache_mode=force_generic_plan;prepare unknown_arr(bigint[]) as "+q.replace('array[501,502,503]::bigint[]','$1'))
x=custom(plan('execute unknown_arr(array[501,502,503])'))[0]
assert x['Plan Rows']==prior and x['Reverse hits']==2
rows('deallocate unknown_arr;reset plan_cache_mode')
note('G7-D2',generic_rows=x['Plan Rows'],hits=x['Reverse hits'])
z=custom(plan(q))[0]
assert z['Plan Rows']==3 and z['Estimated targets']==3 and z['Actual Rows']==2
note('G7-D3',literal_rows=z['Plan Rows'],k=1,ties=z['Actual Rows'])
(root/'build/g7.json').write_text(json.dumps(events,indent=1))
