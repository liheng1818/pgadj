"""G2 tests. Isolated, normal binary in tests/run.sh. No benchmark hooks."""
import json
import accept as t
from accept import val,rows,note,reject,status
rows("""create extension pgadj; create extension pg_visibility;
    create table v(vid bigint primary key,label_id int not null);
    create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
      "created At" bigint, other text) with (autovacuum_enabled=false);
    insert into v select i,1 from generate_series(1,4000)i;
    set pgadj.enable_vm=on; set work_mem='128kB';
    insert into e values (1,1,2,1,1),(2,1,3,1,-1),(3,2,4,2,100),
    (4,3,5,1,null),(5,3,4,1,-9223372036854775808),(6,4,5,1,9223372036854775807),
    (7,5,5,1,1),(8,6,7,1,7),(9,6,8,1,8),(10,6,9,2,9);
    update e set "created At"=999 where eid=1;
    insert into e select 10000+i,10,100+i,1,100*i from generate_series(1,84)i;
    insert into e select 20000+i,11,100+i,1,200*i from generate_series(1,85)i;
    insert into e select 16821000+i,17,100+i,1,200*i from generate_series(1,126)i;
    insert into e select 22000+i,18,100+i,1,200*i from generate_series(1,127)i;
    insert into e select 16823000+i,19,100+i,1,200*i from generate_series(1,111)i;
    insert into e select 30000+i,12,1000+i,1,300*i from generate_series(1,1800)i;
    insert into e select 40000+i,12,3000+i,2,400*i from generate_series(1,13)i;
    insert into e select 50000+i,13,14,1,500*i from generate_series(1,1100)i;
    insert into e select 60000+i,15,210+i,2,600*i from generate_series(1,3)i;
    insert into e select 16870000+i,16,310+i,1,700*i from generate_series(1,4)i;
    insert into e select 80000+i,16,320+i,2,800*i from generate_series(1,4)i;""")
def vm(yes):rows('set pgadj.enable_vm='+('on' if yes else 'off'))
def vacuum():
    for h in ['v','e']:rows('vacuum(freeze,analyze) '+h)
def stats():return val('select pgadj.last_scan()')
def create(fmt='C32'):
    return val("select pgadj.create_graph_index('social','v','e',%s,1,'created At')",(fmt,))
def check(u,d='BOTH',k=None,to=None):
    fn='pgadj.walk_property'+('_into' if to else '')
    params=['social',u]+([to] if to else [])+[d,k]
    r=rows('select * from '+fn+'('+','.join(['%s']*len(params))+')',params)
    st=stats()
    ref=rows("""select case when src=%s and %s<>'IN' then dst else src end, eid,type_id,
             case when src=%s and %s<>'IN' then 'OUT' else 'IN' end,"created At"
             from e where ((src=%s and %s<>'IN') or (dst=%s and %s<>'OUT')) and (%s is null or type_id=%s)""",
             (u,d,u,d,u,d,u,d,k,k))
    if to:ref=[z for z in ref if z[0]==to]
    assert sorted(r)==sorted(ref),(u,d,k,to,r[:3],ref[:3])
    assert st['edge_heap']+st['edge_vm']==len(ref)
    return st
for typ,col in [(0,'created At'),(32768,'created At'),(1,'other'),(1,'src'),(1,'missing'),(1,None)]:
    reject('G2-01',"select pgadj.create_graph_index('social','v','e','C32',%d,%s)"%(typ,("'"+col+"'") if col else 'NULL'),{'22023'})
assert not t.objects()
s=create()
assert s['coverage'] and s['cover_column']=='created At' and s['cover_type']==1
assert rows("select indnkeyatts,indnatts,indkey[4] from pg_index,pgadj.registry where indexrelid=ei")==[(4,5,5)]
note('G2-02',registered=True,layout=s['layout'])
st=check(1)
assert st['edge_heap']==2 and st['edge_vm']==0
note('G2-03',hot=val('select "created At" from e where eid=1'),nonvisible=st['edge_heap'])
vacuum()
for fmt in ('C32','W64'):
    if fmt=='W64':s=val("select pgadj.rebuild_graph('social','W64')")
    assert s['cover_column']=='created At' and s['covered_edge_bytes']==(24 if fmt=='C32' else 32)
    assert check(1)['edge_vm']==2 and check(2)['edge_heap']==1
    assert check(3,'OUT')['edge_heap']==2
    for u in (1,2,3,4,5,6,10,11,12,13,14,15,16):
        for d in ('OUT','IN','BOTH'):
            for k in (None,1,2):
                st=check(u,d,k)
                if k==2:assert st['edge_vm']==0
    note('G2-04',layout=fmt,comparisons=117,nullable=True,extremes=True,loops=True)
    def node(u):return val("select pgadj.node('social',%s)",(u,))
    assert not node(1)['rxd'][0] and node(6)['rxd'][0] and not node(15)['rxd'][0]
    assert node(16)['used']==16+16+4*(s['covered_edge_bytes']+s['edge_bytes'])
    note('G2-05',layout=fmt,mixed_bytes=node(16)['used'],three_compact=True,two_covered=True)
    last,first=(17,18) if fmt=='C32' else (10,11)
    assert node(last)['rxd'][0] and not node(last)['dense'][0] and node(first)['dense'][0]
    cutoff=126 if fmt=='C32' else 84
    assert check(last,'OUT')['edge_vm']==cutoff and check(first,'OUT')['edge_vm']==cutoff+1
    note('G2-06',layout=fmt,last_rxd=cutoff,first_dense=cutoff+1)
    if fmt=='C32':
        assert node(19)['used']==2688 and node(17)['used']==3048
        assert check(19,'OUT')['edge_vm']==111 and check(11,'OUT')['edge_vm']==85
        note('G2-13',three_per_page=2688,two_per_page=3072)
    assert node(12)['rxd'][0] and node(12)['dense'][0]
    st=check(12,'OUT',1,2766)
    assert st['branches']>0 and st['leaves']==1 and st['edge_vm']==1
    assert check(13,'BOTH',1,14)['edge_vm']==1100 and check(14,'IN',1,13)['edge_vm']==1100
    note('G2-07',layout=fmt,seek=st['branches'],parallel=1100,spill=True)
    vm(False)
    assert check(12)['edge_heap']==1813
    vm(True)
    assert check(12)['edge_heap']==13
    assert stats()['edge_vm']==1800
    assert val("select count(*) from pgadj.expand('social',12)")==1813 and stats()['edge_heap']==1813
    note('G2-08',layout=fmt,heap_off=1813,heap_on=13,exact=1813)
    for vmstate in (True,False):
        vm(vmstate)
        for limit in (0,1,999,1000):
            ans=rows("select * from pgadj.bfs_min('social',1,5,'OUT',NULL,%s) order by 1",(limit,))
            assert ans==([(2,1),(4,2),(5,3)] if limit<=1 else [(2,1)] if limit==999 else []),ans
        assert len(rows("select * from pgadj.bfs_min('social',12,2,'OUT',1,300000)"))==801
    vm(True)
    note('G2-09',layout=fmt,bfs=True,filtered_before_dedup=True,both_vm_modes=True)
reject('G2-10','update e set "created At"=7',['55000'])
reject('G2-10','alter table e drop column "created At" cascade',['55000'])
reject('G2-10',"select * from pgadj.bfs_min('social',1,1,'OUT',1,NULL)",['22023'])
rows('begin')
rows('update pgadj.registry set cover=cover+1')
reject('G2-10',"select * from pgadj.walk_property('social',1)",['55000'])
rows('rollback')
rows('checkpoint')
s=val("select pgadj.rebuild_graph('social','C32')")
redo=t.cluster('immediate')
vm(True)
assert status()==s and check(12)['edge_vm']==1800
note('G2-11',redo=redo,coverage=s['cover_column'])
rows("select pgadj.drop_graph_index('social')")
s=val("select pgadj.create_graph_index('social','v','e')")
assert not s['coverage']
reject('G2-12',"select * from pgadj.walk_property('social',1)",['55000'])
assert val("select count(*) from pgadj.walk('social',12)")==1813
note('G2-12',disabled=True,compact=True)
(t.root/'build/g2.json').write_text(json.dumps(t.events,indent=1))
