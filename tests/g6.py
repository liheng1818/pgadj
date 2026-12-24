"""Production library only. Compare projected rows against the two real heaps."""
import json
from accept import rows,val,root,note,events,reject
rows("""create extension pgadj;
create table v(vid bigint primary key,label_id int not null,stamp bigint,id bigint,
  first_name text,last_name varchar,pad text) with(fillfactor=75,autovacuum_enabled=false);
alter table v alter column first_name set storage external;
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint) with(autovacuum_enabled=false);
insert into v select i,1+(i%2),case when i%3>0 then -10*i end,5*i,
 case when i=35 then repeat('汉ß',5000) when i%4>0 then '王'||i end,
 case when i%5>0 then 'Sø'||i end, repeat('x',410) from generate_series(1,2600)i;
insert into e select i,1,i,1,i*13 from generate_series(2,1300)i;
insert into e select i+10000,1500,i,1,i from generate_series(2,2000,20)i;
insert into e values(20001,1501,33,1,33),(20002,1501,34,1,null),(20003,1501,35,1,26),
 (20004,1501,35,1,7),(20005,35,1501,1,8),(20006,1501,1501,2,null),
 (20007,1501,1502,2,77),(20008,1502,1503,1,54),(20009,1503,1504,1,33);
set pgadj.enable_vm=on;set work_mem='8MB'""")
def vacc():
    for h in ['v','e']:rows('vacuum (analyze) '+h)
def build(fmt):val("select pgadj.create_graph_index('g','v','e',%s,1,'ts','stamp')",(fmt,))
def drop():rows("select pgadj.drop_graph_index('g')")
def st():return val("select pgadj.last_scan()")
def project(v,number='id',a='first_name',b='last_name',mode='auto',d=1):
    ref=rows("select * from pgadj.bfs('g',%s,%s,'OUT',1)",(v,d))
    attr={k:(x,y,z) for k,x,y,z in rows('select vid,'+','.join(t or 'null' for t in (a,b,number))+' from v')}
    got=rows("select * from pgadj.bfs_project('g',%s,%s,'OUT',1,%s,%s,%s,%s)",(v,d,number,a,b,mode))
    assert got==[(k,l,*attr[k]) for k,l in ref]
    s=st()
    assert s['rows']==s['heap_batch_rows']+s['vertex_inline']+s['direct_rows']==len(got)
    return s
vacc()
for fmt in ['C32','W64']:
    build(fmt)
    s=project(1,'stamp',None,None)
    assert s['vertex_inline']==1299 and not s['vertex_heap']
    assert project(1,'id',None,None)['heap_batch_rows']==1299
    assert project(1,'stamp',None,'last_name')['vertex_heap']==1299
    note('G6-A1',fmt=fmt,inline=s['vertex_inline'],noncovered=True,mixed=True)
    s=project(1501)
    assert s['direct_rows']==3
    s=project(1500)
    assert s['direct_rows']==100 and s['sparse_chunks']==1 and s['decision_pages']==100
    note('G6-A2',fmt=fmt,small=3,scattered=s['decision_pages'])
    s=project(1)
    assert s['heap_batch_rows']==1299 and s['heap_groups']==s['decision_pages']<260
    assert project(1,mode='direct')['direct_rows']==1299
    assert project(1500,mode='batch')['heap_batch_rows']==100
    assert project(1,None,'first_name','first_name')['heap_batch_rows']==1299
    note('G6-A3',fmt=fmt,batch=1299,pages=s['heap_groups'],toast=True)
    rows("set work_mem='64kB'")
    assert project(1)['direct_rows']==1299
    rows("set work_mem='8MB'")
    reject('G6-A4',"select * from pgadj.bfs_project('g',1,1,'OUT',1)",['55000'])
    reject('G6-A4',"select * from pgadj.bfs_project('g',1,1,'OUT',1,'id',null,null,'bogus')",['55000'])
    drop()
rows('update v set stamp=999 where vid=19')
build('C32')
s=project(1,'stamp',None,None)
assert 0<s['direct_rows']<1299 and s['vertex_inline']>0
note('G6-A5',partial_vm=s['direct_rows'],inline=s['vertex_inline'])
rows('vacuum v')
assert project(1,'stamp',None,None)['vertex_inline']==1299
def expand(src,kinds,way='BOTH',edge=True,mode='auto',inline=False):
    num='stamp' if inline else 'id'
    cols=[None,None] if inline else ['first_name','last_name']
    args=(src,way,kinds,edge,num,*cols,mode)
    ret=rows("select * from pgadj.expand_project('g',%s::bigint[],%s,%s::int[],%s,%s,%s,%s,%s)",args)
    s=st()
    assert s['rows']==s['direct_rows']+s['heap_batch_rows']+s['vertex_inline']==len(ret)
    cache={}
    for u in set(src):
        cache[u]=[]
        for kind in kinds:
            ref=rows("""select %s,w.neighbor,w.eid,w.type_id,w.edge_value,x.id,x.first_name,x.last_name,x.stamp
                         from pgadj.walk_property('g',%s,%s,%s) with ordinality w
                         join v x on x.vid=w.neighbor order by w.ordinality""",(u,u,way,kind))
            cache[u].extend([(u,d,e,k,t if edge else None,*((h,None,None) if inline else (i,a,b))) for u,d,e,k,t,i,a,b,h in ref])
    assert ret==[row for u in src for row in cache[u]]
    return s
for fmt in ['C32','W64']:
    drop()
    build(fmt)
    for way in ('BOTH','OUT','IN'):
        s=expand([1501,35,1501,2601],[2,1],way)
        assert s['direct_rows']==s['rows']
        assert expand([1501,35],[2,1],way,False,inline=True)['vertex_heap']==0
    assert expand([1502,1503],[1,2],"OUT")["edge_vm"]==2
    note('G6-B1',fmt=fmt,parallel_edges=True,duplicates=True,selfloops=True,reverse=True)
    s=expand([1,1501,1],[1,2])
    assert s['heap_batches']==2 and s['heap_batch_rows']==s['rows']
    assert expand([1],[1],mode='direct')['heap_groups']==0
    assert expand([1500],[1],mode='batch')['heap_batch_rows']==100
    assert expand([1],[1],inline=True)['vertex_inline']==1299
    assert expand([1501]*140,[1,2])['heap_batch_rows']>500
    assert not expand([],[1])['rows']
    note('G6-B2',fmt=fmt,batches=s['heap_batches'],rows=s['rows'],edge_inline=s['edge_vm'],edge_fallback=s['edge_heap'])
    for u,t in [("array[1,null]","array[1]"),("array[1]","array[1,1]"),("array[1]","array[0]"),("array[1]","array[]")]:
        reject('G6-B3',f"select * from pgadj.expand_project('g',{u}::bigint[],'OUT',{t}::int[],true,'id')",['55000'])
def candidates(v,arr,k,kind=None):
    allrows=rows("select * from pgadj.bfs('g',%s,5,'OUT',%s)",(v,kind))
    ref=[(u,d) for u,d in allrows if u in set(arr)]
    if len(ref)>=k:ref=[(u,d) for u,d in ref if d<=ref[k-1][1]]
    got=rows("select * from pgadj.bfs_candidates('g',%s,5,'OUT',%s,%s::bigint[],%s)",(v,kind,arr,k))
    assert ref==got
    return st()
for fmt in ['C32','W64']:
    drop()
    build(fmt)
    s=candidates(1,list(range(2,1102)),20,1)
    assert s['rows']==1100 and s['final_depth']==1
    note('G6-C1',fmt=fmt,ties=s['rows'],cutoff=20)
    s=candidates(1501,[1501,1503,1503,1504,99999],1)
    assert s['candidate_count']==2 and s['final_depth']==2 and s['rows']==1
    assert candidates(1501,[1504],20)['final_depth']==3
    assert candidates(1501,[],20)['rows']==0
    assert candidates(1501,[1501],20)['rows']==0
    assert candidates(1501,[1502,1503,1504],10,1)['rows']==0
    note('G6-C2',fmt=fmt,transit=True,duplicates=True,empty=True,excluded_source=True)
    for what in ('array[1,null]::bigint[],10','array[35]::bigint[],0','array[-1]::bigint[],1'):
        reject('G6-C3',"select * from pgadj.bfs_candidates('g',1,3,'OUT',1,"+what+")",['55000'])
for before in ['C32','W64']:
    drop()
    build(before)
    for col in ['id','stamp']:
        for minimum in [None,6500]:
            orig=rows("select * from pgadj.bfs_vertex('g',1,2,'OUT',1,%s,%s)",(col,minimum))
            for mode in ('auto','direct','batch'):
                got=rows("select * from pgadj.bfs_vertex('g',1,2,'OUT',1,%s,%s,%s)",(col,minimum,mode))
                s=st()
                assert got==orig and len(got)>700
                if mode=='auto' and col=='stamp':assert len(got)==s['vertex_inline']
                elif mode=='direct':assert len(got)==s['direct_rows']
                else:
                    assert s['heap_batch_rows']==sum(d==1 for k,d,v in got)>700,(s,minimum,mode)
                    assert s['direct_rows']==sum(d==2 for k,d,v in got),(s,minimum,mode)
            note('G6-D1',fmt=before,col=col,minimum=minimum,rows=len(orig))
    reject('G6-D2',"select * from pgadj.bfs_vertex('g',1,2,'OUT',1,null,null,null)",['55000'])
    assert rows("select * from pgadj.bfs_vertex('g',1501,3,'OUT',1,null,null,'auto')")==rows("select * from pgadj.bfs_vertex('g',1501,3,'OUT',1)")
(root/'build/g6.json').write_text(json.dumps(events,indent=1))
