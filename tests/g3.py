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

rows('''truncate e;
insert into v values (65535,1),(65536,1);
insert into e select i,10,100+i,1,(i*10)::bigint from generate_series(1,9)i;
insert into e values (16777215,10,65535,1,-100),(16777216,11,10,1,-101);
insert into e select 100+i,10,200+i,2,-i from generate_series(1,3)i;
insert into e select 200+i,11,200+i,1,i from generate_series(1,6)i;
insert into e select 300+i,12,300+i,1,i from generate_series(1,6)i;
insert into e values(307,12,65536,1,0);
insert into e select 1000+i,13,90,1,i from generate_series(1,1200)i;
insert into e select 3000+i,14,100+i,1,-i from generate_series(1,504)i;
insert into e select 4000+i,15,100+i,1,i from generate_series(1,505)i;
insert into e select 6000+i,16,100+i,1,case when i=5 then null when i=6 then '-9223372036854775808'::bigint else i end from generate_series(1,10)i;
insert into e values (6101,17,18,1,-5),(6102,17,18,1,5),(6103,17,17,1,100),(6104,18,19,1,5);
insert into e select 6300+i,10,500+i,3,111 from generate_series(1,900)i''')
vacuum()
for fmt,w in [('C32',16),('W64',24)]:
    build(fmt)
    r=cell(10)
    assert struct.unpack_from('=12H',r,16)==(2,40,10,8,3,200,1,w,4,208+w,3,w)
    word=struct.unpack_from('=Q',r,40+9*8)[0]
    assert word&65535==65535 and word>>16&0xffffff==16777215
    assert val('select ctid::text from e where eid=16777215')==f'({(word>>40)&32767},{word>>55})'
    assert struct.unpack_from('=10q',r,120)==(10,20,30,40,50,60,70,80,90,-100)
    assert walk(10,913,10)['leaves']>0
    assert rows("select eid,edge_value from pgadj.walk_property('social',10,'IN',1)")==[(16777216,-101)]
    assert stats()['packed_keys']==0
    note('G3-B1',fmt=fmt,vid_max=65535,eid_max=16777215,root=True,mixed_directions=True)
    walk(11,7,0);walk(12,7,0)
    note('G3-B2',fmt=fmt,unpacked_above=[65535,16777215])
    for u,n,depth in ((14,504,1),(15,505,2),(13,1200,2)):
        g=val("select pgadj.dense_info('social',%s,1)",(u,))['groups'][0]
        assert g['height']==depth
        b=pg('dense',g['first'])
        assert struct.unpack_from('=I',b,124)[0]==1<<31
        count=struct.unpack_from('=I',b,52)[0]
        assert struct.unpack_from('=q',b,128+8*count)[0]==(-1 if u==14 else 1)
        walk(u,n,n)
    assert rows("select edge_value from pgadj.walk_property_into('social',13,90,'OUT',1)")==[(i,) for i in range(1,1201)]
    assert val("select edge_value from pgadj.walk_property_into('social',15,605,'OUT',1)")==505
    note('G3-B3',fmt=fmt,leaf_cap=504,parallel=1200,last_seek=505)
    assert walk(16,10,10)['edge_heap']==2
    rows("set work_mem='1MB'")  # BFS queue includes the boundary VID 65536
    for flag in ['off','on']:
        rows('set pgadj.enable_vm='+flag)
        assert rows("select * from pgadj.bfs_min('social',17,3,'BOTH',1,5)")==[(18,1),(19,2)]
        assert val("select count(*) from pgadj.walk_property('social',17,'BOTH',1)")==3
        assert stats()['edge_heap']==(3 if flag=='off' else 0)
    note('G3-B4',fmt=fmt,escapes=2,loops=True,mvcc_fallback=True)
    rows('checkpoint')
    rows("select pgadj.rebuild_graph('social',%s)",(fmt,))
    cluster('immediate')
    rows('set pgadj.enable_vm=on')
    walk(13,1200,1200);walk(10,913,10)
    note('G3-B5',fmt=fmt,recovery=True)
    drop()
(root/'build/g3.json').write_text(json.dumps(events,indent=1))
