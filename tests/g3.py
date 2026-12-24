"""Read raw G3 records on disk and compare all three routes with the heap."""
import struct,json
from accept import root,data,rows,val,note,events,cluster,db

rows("""create extension pgadj;
create table v(vid bigint primary key,label_id int not null);
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint);
insert into v select i,1 from generate_series(1,3200)i;
insert into e values(1,1,2,1,100),(2,1,3,1,-999);
insert into e select 16777216+i,4,i+100,1,1700000000000+i from generate_series(1,10)i;
insert into e select 16780000+i,5,i+100,1,-10*i from generate_series(1,1500)i;
set work_mem='128kB';set pgadj.enable_vm=on""")
def vacuum():
    for t in ('v','e'):rows('vacuum(freeze,analyze) '+t)
def build(fmt):
    rows("select pgadj.create_graph_index('social','v','e',%s,1,'ts')",(fmt,))
    rows('checkpoint')
def drop():rows("select pgadj.drop_graph_index('social')")
def node(u):return val("select pgadj.node('social',%s)",(u,))
def pg(t,b):
    path=val('select pg_relation_filepath('+t+') from pgadj.registry')
    with (data/path).open('rb') as f:
        f.seek(8192*b)
        buf=f.read(8192)
    assert len(buf)==8192 and buf[119]==0xb0
    return buf
def cell(u):
    blk,i,_=node(u)['rxd']
    page=pg('rxd',blk)
    width=struct.unpack_from('=I',page,52)[0]
    return page[128+i*width:128+(i+1)*width]
def stats():return val('select pgadj.last_scan()')
def walk(u,count,packed=0):
    ref=rows('select dst,eid,type_id,ts from e where src=%s order by type_id,dst,eid',(u,))
    assert len(ref)==count
    assert rows("select neighbor,eid,type_id from pgadj.walk('social',%s,'OUT')",(u,))==[r[:3] for r in ref]
    t=stats()
    assert t['property_decodes']==0 and t['packed_keys']==packed and t['edge_heap']==0
    assert rows("select neighbor,eid,type_id,edge_value from pgadj.walk_property('social',%s,'OUT')",(u,))==ref
    p=stats()
    assert p['property_decodes']==sum(r[2]==1 for r in ref) and p['packed_keys']==packed
    assert p['edge_heap']==sum(r[2]!=1 or r[3] in (None,-2**63) for r in ref)
    return p
vacuum()
for fmt,w in [('C32',16),('W64',24)]:
    build(fmt)
    n=node(1);off=n['offset'];r=pg('node',n['block'])[off:off+32+3*w]
    assert struct.unpack_from('=qq',r,len(r)-16)==(-999,100)
    assert int.from_bytes(r[32+w:32+w+w//2-4],'little')==3
    assert walk(1,2)['property_decodes']==2
    note('G3-A1',fmt=fmt,reverse_tail=True)
    r=cell(4)
    assert struct.unpack_from('=4H',r,16)==(2,24,10,w)
    assert struct.unpack_from('=10q',r,24+10*w)==tuple(1700000000000+i for i in range(1,11))
    assert walk(4,10)['property_decodes']==10
    note('G3-A2',fmt=fmt,rxd_keys=w,full_width_eid=True)
    group=val("select pgadj.dense_info('social',5,1)")['groups'][0]
    r=pg('dense',group['first'])
    cnt=struct.unpack_from('=I',r,52)[0]
    assert struct.unpack_from('='+str(cnt)+'q',r,128+w*cnt)==tuple(-10*i for i in range(1,cnt+1))
    assert walk(5,1500)['leaves']>1
    assert val("select edge_value from pgadj.walk_property_into('social',5,1400,'OUT',1)")==-13000
    note('G3-A3',fmt=fmt,first_leaf=cnt,seek=True)
    rows("select * from pgadj.bfs('social',5,2,'OUT',1)")
    assert stats()['property_decodes']==0
    assert val("select count(*) from pgadj.bfs_min('social',5,2,'OUT',1,-5000)")==500
    assert stats()['property_decodes']==1500
    note('G3-A4',fmt=fmt,bfs=500,topology_decodes=0)
    drop()
(root/'build/g3.json').write_text(json.dumps(events,indent=1))
