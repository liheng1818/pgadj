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
(root/'build/g4.json').write_text(json.dumps(events,indent=1))
