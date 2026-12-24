"""G4 production library, isolated PostgreSQL instance only."""
import json,struct
from accept import rows,val,root,data,note,events,reject,cluster
rows("""create extension pgadj;
create table v(vid bigint primary key,label_id int not null,stamp bigint,alt bigint, n text) with(fillfactor=75, autovacuum_enabled=false);
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint)
with(autovacuum_enabled=false);
insert into v select i,1+(i%2),case i when 2 then null when 3 then '-9223372036854775808'::bigint
 when 4 then 9223372036854775807 when 5 then 0 else i*(-12)::bigint end,5*i,repeat('z',80)
 from generate_series(1,1200)i;
insert into e select i,1,i,1,2*i from generate_series(2,1100)i;
insert into e values(2000,2,1101,1,4),(2001,1101,1102,1,1),(2002,1102,1,1,7),(2003,1102,1102,1,3);
set work_mem='8MB'""")
def vacuum():
    for h in ('v','e'): rows('vacuum(freeze,analyze,disable_page_skipping) '+h)
def vm(on):rows('set pgadj.enable_vm='+('on' if on else 'off'))
def st():return val('select pgadj.last_scan()')
def drop():rows("select pgadj.drop_graph_index('g')")
def bfs(d,fn='bfs',u=1,direction='OUT'):
    return rows(f"select * from pgadj.{fn}('g',%s,%s,%s,1)",(u,d,direction))
def build(fmt='C32',extra=''):
    return val("select pgadj.create_graph_index('g','v','e',%s,1,'ts'"+extra+")",(fmt,))
vacuum()
for fmt in ('C32','W64'):
    build(fmt)
    vm(False)
    expected=[(u,1) for u in range(2,1101)]
    for limit in (1,4):
        result=bfs(limit)
        assert result==expected+([] if limit==1 else [(1101,2),(1102,3)])
        a=st()
        assert a['vertex_heap']==len(result)+1 and a['vertex_fetch_inits']==1
    note('G4-A1',fmt=fmt,visits=a['vertex_heap'],inits=1,terminal=1099)
    vm(True)
    assert bfs(1)==expected and st()['vertex_fetch_inits']==st()['vertex_heap']==0
    assert bfs(2,u=1201)==[] and not st()['vertex_fetch_inits']
    assert bfs(1,u=2)==[(1101,1)] and not st()['vertex_fetch_inits']
    note('G4-A2',fmt=fmt,lazy=True,absent=True)
    drop()
    rows('update v set alt=alt+1 where vid=511')
    build(fmt)
    assert bfs(1)==expected
    a=st()
    assert a['vertex_fetch_inits']==1 and a['vertex_vm']>0 and a['vertex_heap']>0
    note('G4-A3',fmt=fmt,vm=a['vertex_vm'],fallback=a['vertex_heap'])
    drop()
    vacuum()

def physical(fmt):
    rows('checkpoint')
    path=val('select pg_relation_filepath(node) from pgadj.registry')
    raw=(data/path).read_bytes()
    width,slots=(80,100) if fmt=='C32' else (104,77)
    assert len(raw)==(1200//slots+2)*8192
    for u,stamp in rows('select vid,stamp from v'):
        page=(1+u//slots)*8192
        slot=u%slots
        assert struct.unpack_from('=I',raw,page+116)[0]>>28==13
        assert struct.unpack_from('=Q',raw,page+120)[0]==3
        assert bool(raw[page+8160+slot//8] & (1<<(slot%8)))==(stamp is None)
        assert struct.unpack_from('=q',raw,page+128+slot*width+8)[0]==(stamp or 0)
    return len(raw)
for fmt in ('C32','W64'):
    info=build(fmt,", 'stamp'")
    assert info['vertex_column']=='stamp' and info['cover_column']=='ts'
    assert 'INCLUDE (stamp)' in val('select pg_get_indexdef(vi) from pgadj.registry')
    assert bfs(1)==expected
    size=physical(fmt)
    note('G4-B1',fmt=fmt,rows=1200,bytes=size,extremes=True)
    rows("begin;select pgadj.rebuild_graph('g');rollback")
    assert val("select pgadj.graph_status('g')")['generation']==info['generation']
    assert val("select pgadj.rebuild_graph('g')")['vertex_column']=='stamp'
    assert physical(fmt)==size
    assert val("select sum(edge_value) from pgadj.walk_property('g',1,'OUT')")==sum(2*u for u in range(2,1101))
    note('G4-B2',fmt=fmt,rollback=True,rebuild=True,edge_value=True)
    drop()
for col in ('vid','label_id','n','missing',''):
    reject('G4-B3',f"select pgadj.create_graph_index('g','v','e','C32','{col}')",{'22023'})
    assert not val("select count(*) from pgadj.registry")
rows('checkpoint')
assert val("select pgadj.create_graph_index('g','v','e','C32','stamp')")['vertex_coverage']
cluster('immediate')
assert bfs(1)==expected
assert not val("select pgadj.graph_status('g')")['coverage']
note('G4-B4',recovered=True,vertex_only=True,bytes=physical('C32'))
drop()

def project(depth,col=None,minimum=None):
    return rows("select * from pgadj.bfs_vertex('g',1,%s,'OUT',1,%s,%s)",(depth,col,minimum))
def check_answers(depth,col=None,minimum=None):
    key=col or 'stamp'
    prop={k:v for k,v in rows('select vid,'+key+' from v')}
    ref=bfs(depth) if minimum is None else rows("select * from pgadj.bfs_min('g',1,%s,'OUT',1,%s)",(depth,minimum))
    assert st()['vertex_inline']==0
    assert project(depth,col,minimum)==[(i,d,prop[i]) for i,d in ref]
    t=st()
    assert t['vertex_heap']+t['vertex_vm']==len(ref)+1
    return t
for fmt in ('C32','W64'):
    vacuum()
    build(fmt,", 'stamp'")
    vm(True)
    for d in (1,2,4):
        z=check_answers(d)
        assert not z['vertex_heap'] and not z['vertex_fetch_inits'] and z['vertex_inline']==z['rows']
        assert z['property_decodes']==0
    assert project(1)[:4]==[(2,1,None),(3,1,-2**63),(4,1,2**63-1),(5,1,0)]
    assert project(0)==[] and bfs(1,'bfs_vertex',u=1201)==[]
    note('G4-C1',fmt=fmt,rows=z['rows'],inline=z['vertex_inline'],heap=0)
    z=check_answers(1,'alt')
    assert z['vertex_heap']==1099 and not z['vertex_inline'] and z['vertex_fetch_inits']==1
    vm(False)
    z=check_answers(1)
    assert z['vertex_heap']==1100 and not z['vertex_inline'] and z['vertex_fetch_inits']==1
    note('G4-C2',fmt=fmt,noncovered=1099,all_heap=1100)
    vm(True)
    z=check_answers(2,None,2000)
    assert z['vertex_inline']==101 and z['property_decodes']>=1099 and z['edge_heap']==0
    for col in ('vid','label_id','n','missing'):
        reject('G4-C3',f"select * from pgadj.bfs_vertex('g',1,1,'OUT',1,'{col}')",{'55000'})
    note('G4-C3',fmt=fmt,both=True,selected=101)
    drop()
    rows('update v set stamp=stamp+1 where vid=511')
    build(fmt,", 'stamp'")
    z=check_answers(1)
    assert 0<z['vertex_inline']<1099 and z['vertex_fetch_inits']==1 and z['vertex_heap']>0
    live=z['vertex_inline']
    vacuum()
    assert check_answers(1)['vertex_inline']==1099
    cluster('immediate')
    vm(True)
    assert check_answers(1)['vertex_inline']==1099
    note('G4-C4',fmt=fmt,partial=live,post_vacuum=1099,recovery=True)
    drop()
    build(fmt)
    reject('G4-C5',"select * from pgadj.bfs_vertex('g',1,1)",{'55000'})
    assert check_answers(1,'stamp')['vertex_heap']==1099
    drop()
rows("""insert into v select i,1,i*5,i*6,'x' from generate_series(1201,9600)i;
        insert into e select i+5000,1,i,1,42 from generate_series(1201,9600)i""")
vacuum()
build(extra=", 'stamp'")
vm(True)
z=check_answers(1)
assert z['vertex_inline']==9499
rows("set work_mem='96kB'")
z=check_answers(1)
assert z['vertex_inline']==9499 and z['result_spilled']
note('G4-C6',two_batches=True,small_work_mem=True,rows=z['rows'])
drop()
# Alternate VM bits on different vertex heap pages. The exact set is
# derived from pg_visibility, including any non-HOT destination page.
rows("create extension pg_visibility;set work_mem='8MB'")
vacuum()
rows("update v set stamp=stamp+7 where vid in (11,171,349,701,3800,6000,9500)")
for fmt in ('C32','W64'):
    build(fmt,", 'stamp'")
    vm(True)
    missing=val("""select count(*) from v join pg_visibility_map('v') m
        on (v.ctid::text::point)[0]::bigint=m.blkno
        where (v.vid<=1100 or v.vid>1200) and not m.all_visible""")
    start=val("""select count(*) from v join pg_visibility_map('v') m
        on (v.ctid::text::point)[0]::bigint=m.blkno where v.vid=1 and not m.all_visible""")
    assert 0<missing<9500
    for size in ('8MB','96kB'):
        rows("set work_mem='"+size+"'")
        z=check_answers(1)
        assert z['vertex_inline']==9499-missing+start
        assert z['vertex_heap']==missing and z['vertex_fetch_inits']==1 and z['edge_heap']==0
        assert z['terminal_rows']==(9499 if size=='8MB' else 0)
        note('G4-D1',fmt=fmt,size=size,expected=missing,observed=z['vertex_heap'])
    rows("set work_mem='8MB'")
    for on in [True,False,True]:
        vm(on)
        ref=bfs(4)
        t=st()
        extra=val("""select count(*) from v join pg_visibility_map('v') m
            on (v.ctid::text::point)[0]::bigint=m.blkno where vid in(1101,1102) and not m.all_visible""")
        assert t['vertex_heap']==(missing+extra if on else len(ref)+1)
        assert t['vertex_inline']==0 and t['vertex_fetch_inits']==1
        assert t['direct_keys']>0 and not t['property_decodes']
        assert ref==[(u,1) for u in list(range(2,1101))+list(range(1201,9601))]+[(1101,2),(1102,3)]
        note('G4-D2',fmt=fmt,vm=on,vertices=len(ref),keys=t['direct_keys'])
    drop()
# Two consecutive wide intermediate layers. Include Inline, RXD, Dense
# and a filtered edge run. A narrow work_mem must keep the scalar path.
rows("""insert into v select i,1,i*2,i*3,'w' from generate_series(9601,10200)i;
 insert into e select 50000+i,i+1,9600+i,1,i from generate_series(1,600)i;
 insert into e select 60000+i,9600+i,2,1,i from generate_series(1,600)i;
 insert into e select 70000+i,640,1101+i,1,i from generate_series(1,90)i;
 insert into e select 80000+i,680,1101+i,1,i from generate_series(1,7)i""")
vacuum()
for fmt in ('C32','W64'):
    build(fmt,", 'stamp'")
    for use_vm in [True,False]:
        vm(use_vm)
        for threshold in [None,2]:
            rows("set work_mem='8MB'")
            st1=check_answers(3,None,threshold)
            wide=project(3,None,threshold)
            assert st1['route_rows']>=10000 and 0<st1['route_pages']<st1['route_rows']//5
            assert st1['vertex_inline']==(len(wide) if use_vm else 0)
            assert st1['vertex_fetch_inits']==int(not use_vm)
            assert st1['property_decodes']>10000 if threshold else not st1['property_decodes']
            rows("set work_mem='96kB'")
            assert project(3,None,threshold)==wide
            low=st()
            assert low['route_rows']==low['route_pages']==0 and low['result_spilled']
            for name in ('vertex_inline','vertex_heap','edge_heap','edge_vm','property_decodes','direct_keys'):
                assert low[name]==st1[name],name
            note('G4-E1' if threshold is None else 'G4-E2',fmt=fmt,vm=use_vm,rows=len(wide),
                 grouped=st1['route_rows'],pages=st1['route_pages'],scalar=low['route_rows'])
    drop()
(root/'build/g4.json').write_text(json.dumps(events,indent=1))
