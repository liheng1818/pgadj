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
(root/'build/g7.json').write_text(json.dumps(events,indent=1))
