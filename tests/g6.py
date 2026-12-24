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
(root/'build/g6.json').write_text(json.dumps(events,indent=1))
