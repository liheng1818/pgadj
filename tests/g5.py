"""PostgreSQL 18 production extension, new private cluster."""
import json
from accept import rows,val,root,note,events,reject
rows("""create extension pgadj;
create table v(vid bigint primary key,label_id int not null,first_name text,last_name varchar,
    derived text generated always as (first_name) virtual)
    with(fillfactor=70,autovacuum_enabled=false);
alter table v alter column first_name set storage external;
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null)
    with(autovacuum_enabled=false);
insert into v(vid,label_id,first_name,last_name)
select i,1+i%2,case when i=37 then repeat('林ø',6000) when i%4>0 then '李'||i end,
       case i%5 when 1 then '' when 2 then null else 'Łódź'||i end
from generate_series(1,1700) i order by i*113%1703;
insert into e select i,1,i,1 from generate_series(2,1300)i;
insert into e values(1400,2,1301,1),(1401,3,1301,1),(1402,1301,1302,1),
    (1403,1302,1,1),(1404,7,7,1),(1405,7,8,2),(1406,1,7,1);
set pgadj.enable_vm=on;set work_mem='8MB'""")
for h in ('v','e'): rows('vacuum (analyze) '+h)
def st():return val('select pgadj.last_scan()')
def build(fmt):
    val("select pgadj.create_graph_index('g','v','e',%s)",(fmt,))
def drop(): rows("select pgadj.drop_graph_index('g')")
def project(mode='direct',d=3,v=1,a='first_name',b='last_name',way='OUT'):
    return rows("select * from pgadj.bfs_text('g',%s,%s,%s,1,%s,%s,%s)",(v,d,way,a,b,mode))
def expected(d=3,v=1,way='OUT'):
    ref=rows("select * from pgadj.bfs('g',%s,%s,%s,1)",(v,d,way))
    names={k:(a,b) for k,a,b in rows("select vid,first_name,last_name from v")}
    return [(k,l,*names[k]) for k,l in ref]
for fmt in ('C32','W64'):
    build(fmt)
    ref=expected()
    assert project()==ref and len(ref)==1301
    s=st()
    assert s['vertex_text_rows']==s['vertex_heap']==len(ref) and s['vertex_fetch_inits']==1
    assert s['vertex_vm']==1 and s['vertex_inline']==0
    assert project(d=0)==project(v=1701)==[]
    assert project(v=1302,d=1)==expected(1,1302)
    assert project(way='BOTH')==expected(way='BOTH')
    assert project(a='last_name')==[(k,d,b,b) for k,d,a,b in ref]
    note('G5-A1',fmt=fmt,rows=len(ref),scalar=True,vm=s['vertex_vm'],inits=s['vertex_fetch_inits'])
    assert any(len(a or '')==12000 for _,_,a,b in ref)
    assert any(a is None and b is None for _,_,a,b in ref)
    note('G5-A2',fmt=fmt,external_chars=12000,nullable=True,varchar=True,utf8=True,repeat_column=True)
    drop()
build('C32')
for a,b,mode in [("'bad'","'last_name'","'direct'"),("'label_id'","'last_name'","'direct'"),
    ("'derived'","'last_name'","'direct'"),("'first_name'","'last_name'","'bad'"),
    ("'first_name'","null","'direct'"),("'first_name'","'last_name'","null")]:
    reject('G5-A3',f"select * from pgadj.bfs_text('g',1,2,'OUT',1,{a},{b},{mode})",['55000'])
rows("begin isolation level repeatable read")
assert project()==expected()
rows("commit")
rows("begin isolation level serializable")
reject('G5-A4',"select * from pgadj.bfs_text('g',1,2,'OUT',1,'first_name','last_name')",['0A000'])
rows("rollback")
drop()
for fmt in ('C32','W64'):
    build(fmt)
    pages=val("select count(distinct (ctid::text::point)[0]) from v where vid between 2 and 1300")
    ref=expected()
    assert project('batch')==ref
    s=st()
    assert s['heap_groups']==pages and s['heap_batch_rows']==1299 and s['heap_batches']==1
    assert s['vertex_heap']==s['vertex_text_rows']==len(ref)
    assert project('batch',b='first_name')==[(k,d,a,a) for k,d,a,b in ref]
    assert project('batch',v=1302,d=1)==expected(1,1302) and st()['heap_groups']==0
    assert rows("select * from pgadj.bfs_text('g',1,3,'OUT',1,'first_name','last_name')")==ref
    note('G5-B1',fmt=fmt,pages=pages,rows=s['heap_batch_rows'],scalar=2,shuffled=True)
    rows("begin isolation level repeatable read")
    assert project('batch')==ref
    rows("commit")
    drop()
# The heap has mixed VM bits and pre-build HOT successors.
old=val("select ctid::text from v where vid=5")
rows("update v set first_name='最新',last_name=null where vid=5")
new=val("select ctid::text from v where vid=5")
assert old.split(',')[0]==new.split(',')[0] and old!=new
build('C32')
ref=expected()
for m in ('batch','direct'):
    assert project(m)==ref and (5,1,'最新',None) in ref
    note('G5-B2',mode=m,old=old,new=new,rows=len(ref))
rows('vacuum v')
assert project('batch')==project()==ref
drop()
# One batch fills the byte budget with incompressible-width stored data.
rows("update v set first_name=repeat('w',1100) where vid%2=0")
build('C32')
ref=expected()
assert project('batch')==ref
s=st()
assert 0<s['heap_batch_rows']<1299 and s['vertex_text_rows']==1301 and s['vertex_heap']<=1302
note('G5-B3',rows=s['rows'],batch=s['heap_batch_rows'],wide_direct=s['rows']-s['heap_batch_rows'])
rows("set work_mem='64kB'")
assert project('batch')==ref
s=st()
assert s['heap_batch_rows']==0 and s['result_spilled']
note('G5-B4',low_memory=True,spilled=s['result_spilled'],direct=s['rows'])
rows("set work_mem='8MB'")
drop()
rows("""insert into v(vid,label_id,first_name,last_name)
select i,1,'family','name'||i from generate_series(1701,10500)i;
insert into e select i,1,i,1 from generate_series(1701,10500)i""")
build('W64')
ref=expected(1)
assert project('batch',1)==ref and st()['heap_batches']==2
note('G5-B5',chunks=2,rows=len(ref))
(root/'build/g5.json').write_text(json.dumps(events,indent=1))
