"""G8 storage. Real PG18 pages, independent heap-based results."""
import json
from accept import root,rows,val,note,events,reject
rows("""create extension pgadj;
set pgadj.enable_vm=on;
set work_mem='8MB';
create table v(vid bigint primary key,label_id integer not null,biz bigint,f text,l varchar,stamp bigint)
 with (autovacuum_enabled=false,fillfactor=75);
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint)
 with (autovacuum_enabled=false);
insert into v select i,1,i+9000,'名'||i,'L'||i,-i from generate_series(1,1700)i;
insert into e select i,1,i+1,1,i from generate_series(1,80)i;
insert into e select i+100,i+90,1,1,-i from generate_series(1,90)i;
insert into e values(201,1,1,1,0),(202,1,2,1,null),(203,1,3,2,8);
insert into e select 300+i,300,i+300,1,i from generate_series(1,600)i;
insert into e select 1000+i,1000,i+1000,1,i from generate_series(1,150)i;
insert into e select 1200+i,1200,i+1200,1,i from generate_series(1,252)i;
insert into e select 1500+i,i+1200,1200,1,i from generate_series(1,252)i""")
for t in ('v','e'):rows('vacuum analyze '+t)
def build(layout,fmt='C32'):
    rows('set pgadj.dense_layout='+layout)
    val("select pgadj.create_graph_index('g','v','e',%s,1,'ts','stamp')",(fmt,))
    rows('reset pgadj.dense_layout')
def drop():rows("select pgadj.drop_graph_index('g')")
def last():return val('select pgadj.last_scan()')
def info(i):return val("select pgadj.dense_info('g',%s,1)",(i,))
def check(i=1):
    for d in ('IN','OUT','BOTH'):
        for typ in (None,1,2):
            a=rows("select neighbor,eid,type_id,edge_value from pgadj.walk_property('g',%s,%s,%s)",(i,d,typ))
            b=rows("""select case when src=%s then dst else src end,eid,type_id,ts from e
             where ((src=%s and %s<>'IN') or (dst=%s and %s<>'OUT')) and (%s is null or type_id=%s)""",(i,i,d,i,d,typ,typ))
            assert sorted(a)==sorted(b),(i,d,typ,len(a),len(b))
            if typ==1 and i==1:assert last()['leaves']==1
            assert rows("select * from pgadj.walk_property_into('g',%s,2,%s,%s)",(i,d,typ))==rows(
                "select * from pgadj.walk_property('g',%s,%s,%s) where neighbor=2",(i,d,typ))
            c=rows("select neighbor from pgadj.bfs('g',%s,1,%s,%s)",(i,d,typ))
            assert sorted(v for v, in c)==sorted(set(v[0] for v in b)-{i})
for fmt in ('C32','W64'):
    build('paired',fmt)
    z=info(1)
    assert len(z['groups'])==2 and z['directories']==1 and z['groups'][0]['root']==z['groups'][1]['root']
    check()
    note('G8-A1',layout=fmt,shared=z['groups'][0]['root'],loop_parallel=True)
    assert info(1200)['groups'][0]['first']!=info(1200)['groups'][1]['first']
    assert info(300)['groups'][0]['height']>1
    check(1200)
    note('G8-A2',layout=fmt,overflow=True,tree=True)
    rows('set pgadj.enable_vm=off')
    check()
    rows('set pgadj.enable_vm=on')
    note('G8-A3',layout=fmt,verified_heap=True)
    drop()
for fmt in ('C32','W64'):
    build('direct',fmt)
    for i in (1,1000):
        z=info(i)
        assert z['directories']==0 and len(z['groups'])==(2 if i==1 else 1)
        check(i)
        assert last()['directories']==0
    note('G8-B1',layout=fmt,bypass=True,single=True,paired=True)
    for i in (300,1200):
        assert info(i)['directories']==1
        check(i)
    note('G8-B2',layout=fmt,oversize_fallback=True)
    a=rows("select * from pgadj.walk('g',1,'BOTH',2)")
    assert len(a)==1 and last()['directories']==last()['leaves']==0
    assert len(rows("select * from pgadj.walk('g',1000,'IN',1)"))==0
    assert val("select pgadj.has_edge('g',1,2,'OUT',1)")
    note('G8-B3',layout=fmt,other_type=True,one_way=True)
    drop()
(root/'build/g8.json').write_text(json.dumps(events,indent=1))
