"""Stage B on a freshly initialized private PostgreSQL 18, including WAL replay."""
import accept as t
from accept import rows,val,note,reject,connect,cluster,status,inventory,objects
from pathlib import Path
import json, random, struct
import subprocess

def build(fmt='C32',con=None):
    return val("select pgadj.create_graph_index('social','vertex','edge',%s)",(fmt,),con)

def rebuild(fmt=None,con=None):
    return val("select pgadj.rebuild_graph('social',%s)",(fmt,),con)

def drop():
    rows("select pgadj.drop_graph_index('social')")
    assert not objects()

def node(v,con=None):
    return val("select pgadj.node('social',%s)",(v,),con)

def expand(v,d='BOTH',kind=None):
    return rows("select neighbor,eid,type_id,dir,visible_tid::text from pgadj.expand('social',%s,%s,%s)",(v,d,kind))

def addr(v,fmt):
    return val("select pgadj.address(%s,%s)",(v,fmt))

def sizes():
    return rows('select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry')[0]

def setup():
    rows(Path('tests/fixture.sql').read_text())
    rows("""create function pgadj.fault(oid,int) returns void as '$libdir/pgadj','pgadj_test_fault'
            language c strict; revoke all on function pgadj.fault(oid,int) from public;
            alter table edge add column payload text""")
    settings=dict(rows("select name,setting from pg_settings where name in ('server_version','block_size','segment_size','data_checksums','fsync','full_page_writes','synchronous_commit','autovacuum')"))
    assert all(settings[k]=='on' for k in ('fsync','synchronous_commit','full_page_writes','data_checksums'))
    assert settings['block_size']=='8192' and settings['segment_size']=='131072'
    note('B01',settings=settings)

def reset(vertices,edges=()):
    rows('truncate vertex,edge')
    with t.db.cursor() as cur:
        cur.executemany("insert into vertex values(%s,%s,%s)",vertices)
        cur.executemany("insert into edge values(%s,%s,%s,%s)",edges)

def b02():
    reset([])
    build()
    assert sizes()==(8192,8192,8192) and node(1) is None and not expand(1)
    drop()
    reset([(1,65535,'one'),(201,3,'last')],[(2**32-1,201,1,32767)])
    a=build()
    assert sizes()==(32768,8192,8192) and node(1)['label_id']==65535
    assert all(node(i) is None for i in [2,99,100,101,150,200,202,2**32-1])
    assert node(1)['edges'][0]['eid']==2**32-1
    assert addr(2**32-1,'C32')['block']==42949673
    lim=77*(2**32-2)-1
    assert addr(lim,'W64')['block']==2**32-2
    for vid,fmt in [(0,'C32'),(-1,'W64'),(2**32,'C32'),(lim+1,'W64'),(2**63-1,'W64'),(10,'W32')]:
        reject('B02',f"select pgadj.address({vid},'{fmt}')",{'55000'})
    reject('B02',"select pgadj.node('social',4294967296)",{'55000'})
    before=node(1)
    b=rebuild('W64')
    assert a['id']==b['id'] and a['generation']!=b['generation'] and b['node_bytes']==104
    assert node(1)['edges']==before['edges'] and node(201)['slot']==47
    assert rebuild()['layout']=='W64'
    reject('B02',"select pgadj.rebuild_graph('social','A')",{'55000'})
    note('B02',empty=True,holes=8,C32_max_eid=2**32-1,W64_max_vid_arithmetic=lim,
         id=a['id'],old=a['generation'],new=b['generation'],layout=b['layout'])
    drop()
    reset([(1,1,'a'),(2,2,'b')],[(2**63-1,1,2,32767)])
    w=build('W64')
    assert expand(1)[0][1]==2**63-1
    reject('B02',"select pgadj.rebuild_graph('social','C32')",{'55000'})
    assert status()==w and expand(2)[0][1]==2**63-1
    note('B02',W64_max_eid=2**63-1,failed_narrow_kept_generation=w['generation'])
    drop()

def b03():
    reset([(i,i,'v'+str(i)) for i in range(1,6)],[(42,1,2,2),(12,1,3,1),(15,4,1,1),(5,2,3,1)])
    for fmt in ('C32','W64'):
        build(fmt)
        nodes=[node(i) for i in range(1,6)]
        assert [len(n['edges']) for n in nodes]==[3,2,2,1,0]
        assert all(n['block']==1 for n in nodes) and sizes()==(16384,8192,8192)
        assert [x[1] for x in expand(1)]==[12,15,42]
        assert not expand(3,'OUT') and [x[1] for x in expand(3,'IN')]==[12,5]
        assert [x[1] for x in expand(1,'OUT',1)]==[12] and not expand(5)
        reject('B03',"select * from pgadj.expand('social',1,'SIDE')",{'22023'})
        reject('B03',"select * from pgadj.expand('social',1,'BOTH',0)",{'22023'})
        note('B03',layout=fmt,degrees=[len(n['edges']) for n in nodes],in_only=3,sizes=sizes(),node1=nodes[0])
        drop()

def b04():
    reset([(1,7,'a'),(2,9,'b')],[(8,1,2,3),(7,1,2,3),(9,2,1,1)])
    for fmt in ('C32','W64'):
        build(fmt)
        assert [x[1] for x in expand(1)]==[9,7,8] and [x[1] for x in expand(2)]==[9,7,8]
        for n,label in ((1,7),(2,9)):
            r=node(n)
            assert r['label_id']==label and r['slot']==n and r['block']==1
            assert val("select vid from vertex where ctid=%s::tid",(r['visible_tid'],))==n
        note('B04',same_page=True,parallel_preserved=True,layout=fmt,readback=[node(1),node(2)])
        drop()
    reset([(1,7,'a'),(2,9,'b')],[(7,1,1,1),(8,1,2,1)])
    build()
    assert len(node(1)['edges'])==3 and [x[1] for x in expand(1)]==[7,8]
    assert [x[1] for x in expand(1,'IN')]==[7] and [x[1] for x in expand(1,'OUT')]==[7,8]
    note('B04',loop=node(1),both=expand(1))
    drop()

def b05():
    for i,kind in enumerate(('old_format','stale_generation','wrong_store','wrong_owner','wrong_block',
                             'bad_count','wrong_layout','missing_live_tid','short_header','truncate',
                             'other_vertex_tid','bad_reference'),1):
        rows('begin')
        build()
        rows('select pgadj.fault(node,%s) from pgadj.registry',(i,))
        case='B04' if i==1 else 'B05'
        reject(case,"select pgadj.node('social',1)",{'55000'})
        rows('rollback')
        assert not objects()
        note(case,fault=kind,rollback=True)
    reject('B05',"select pgadj.address(9223372036854775807,'W64')",{'55000'})
    build()
    assert node(99) is None
    drop()

def b06():
    reset([(1,1,'initial'),(2,1,'target')],[(1,1,2,1)])
    old=connect()
    rows('begin isolation level repeatable read',con=old)
    roots=rows("select v.ctid::text,e.ctid::text from vertex v cross join edge e where v.vid=1",con=old)[0]
    rows("update vertex set prop='new' where vid=1;update edge set payload='changed'")
    current=rows("select v.ctid::text,e.ctid::text from vertex v cross join edge e where v.vid=1")[0]
    assert all(a!=b for a,b in zip(roots,current))
    build()
    n=node(1)
    assert (n['root_tid'],n['edges'][0]['root_tid'])==roots,(roots,current,n)
    assert (n['visible_tid'],n['edges'][0]['visible_tid'])==current
    assert val("select prop from vertex where ctid=(pgadj.node('social',1)->>'visible_tid')::tid")=='new'
    assert val("select payload from edge where ctid=(select visible_tid from pgadj.expand('social',1))")=='changed'
    rows('commit',con=old);old.close()
    rows('vacuum vertex');rows('vacuum edge')
    assert node(1)==n
    reject('B06',"update vertex set prop='no'",{'55000'})
    reject('B06',"delete from edge",{'55000'})
    note('B06',vertex_edge_roots=roots,visible=current,hot_after_vacuum=True,properties=['new','changed'])
    drop()

def b07():
    cases=[
        ('fourth_entry',[(i,1,'') for i in range(1,6)],[(i,i,1,1) for i in range(2,6)]),
        ('self_loop_overflow',[(1,1,'')],[(1,1,1,1),(2,1,1,1)]),
        ('bad_vid',[(0,1,'')],[]),('gap',[(2000000,1,'')],[]),('C32_overflow',[(2**32,1,'')],[]),
        ('bad_label',[(1,65536,'')],[]),('bad_type',[(1,1,'')],[(1,1,1,32768)]),
        ('zero_type',[(1,1,'')],[(1,1,1,0)]),('zero_eid',[(1,1,'')],[(0,1,1,1)])]
    for case,v,e in cases:
        reset(v,e)
        if case in ('fourth_entry','self_loop_overflow'):
            build()
            assert len(node(1)['edges'])==4 and node(1)['slot_bytes']==128
            note('B07',promoted=case,physical_items=4)
            drop()
            continue
        reject('B07',"select pgadj.create_graph_index('social','vertex','edge')",{'55000'})
        assert not objects() and not rows('select * from pgadj.registry')
        rows("update vertex set prop='writable'")
        note('B07',rejected=case,published=0)
    rows("create table unbound (like edge including all);insert into unbound values(1,1,2,1)")
    reset([(1,1,''),(3,1,'')])
    reject('B07',"select pgadj.create_graph_index('social','vertex','unbound')",{'55000'})
    assert not objects()
    rows("drop table unbound")

def b08():
    rng=random.Random(8071)
    vertices=[(i,1+i%13,str(i)) for i in range(1,241)]
    ends=list(range(1,241))*3
    rng.shuffle(ends)
    edges=[(1+i//2,ends[i],ends[i+1],rng.randint(1,7)) for i in range(0,len(ends),2)]
    rng.shuffle(edges)
    reset(vertices,edges)
    # Independent relational oracle including physical row identifiers.
    oracle=rows("""select src,dst,eid,type_id,'OUT' as dir,ctid::text from edge
                    union all select dst,src,eid,type_id,'IN',ctid::text from edge
                    order by 1,2,3,4,5,6""")
    assert len(oracle)==720
    for layout in ('C32','W64'):
        s=build(layout)
        actual=rows("""select v.vid,x.neighbor,x.eid,x.type_id,x.dir,x.visible_tid::text
                from vertex v cross join lateral pgadj.expand('social',v.vid,'OUT') x
                union all select v.vid,x.neighbor,x.eid,x.type_id,x.dir,x.visible_tid::text
                from vertex v cross join lateral pgadj.expand('social',v.vid,'IN') x
                order by 1,2,3,4,5,6""")
        assert actual==oracle and s['build_vertex_roots']==240 and s['build_edge_roots']==360
        assert sizes()==((4 if layout=='C32' else 5)*8192,8192,8192)
        note('B08',seed=8071,layout=layout,vertices=240,edges=360,incidences=len(actual),
             mismatches=0,sizes=sizes(),loops=sum(a==b for _,a,b,_ in edges))
        drop()

def b09():
    # Fully populated, non-sparse build on the same graph as B08.
    rows('checkpoint')
    live=build()
    before=[node(i) for i in range(1,241)]
    redo=cluster('immediate')
    assert status()==live and [node(i) for i in range(1,241)]==before
    note('B09',phase='committed_create',validated=240,redo=redo,generation=live['generation'],sizes=sizes())
    rows('checkpoint')
    dying=connect()
    rows("begin",con=dying)
    aborted=rebuild('W64',dying)
    files=val("select file_ids[3:7]::text[] from pgadj.registry",con=dying)
    assert node(240,dying)['block']==4
    rows("select pg_logical_emit_message(true,'pgadj_b','flush')")
    redo=cluster('immediate')
    dying.close()
    assert status()==live and [node(i) for i in range(1,241)]==before
    rows('checkpoint')
    pending=rows('select * from pgadj.recover_unpublished()')
    assert len(pending)==5 and {str(x[1]) for x in pending}==set(files), (pending,files)
    assert all(x[0]==aborted['generation'] and not x[3] for x in pending)
    assert t._file_rows()[files[2]]==5*8192
    rows('begin')
    assert len(rows('select * from pgadj.recover_unpublished(true)'))==5
    rows('rollback')
    assert rows('select * from pgadj.recover_unpublished()')==pending
    assert len(rows('select * from pgadj.recover_unpublished(true)'))==5
    rows('checkpoint')
    assert not set(files).intersection(t._file_rows()) and not rows('select * from pgadj.recover_unpublished()')
    note('B09',phase='uncommitted_rebuild',validated=240,redo=redo,restored=live['generation'],aborted=aborted['generation'],
         node_blocks=5,dry_run=pending,cleanup_rollback=True,reclaimed=5,repeat=0)
    newer=rebuild('W64')
    redo=cluster('immediate')
    assert status()==newer
    for i,orig in enumerate(before,1):
        n=node(i)
        assert (n['block'],n['slot'])==(1+i//77,i%77)
        assert all(orig[k]==n[k] for k in ('vid','root_tid','visible_tid','label_id','edges'))
    note('B09',phase='committed_rebuild',validated=240,redo=redo,generation=newer['generation'],sizes=sizes())
    drop()

def b10():
    build()
    other=connect()
    rows("prepare cached_node as select pgadj.node('social',240)")
    rows("begin isolation level repeatable read")
    old=val("execute cached_node")
    rows("set lock_timeout='250ms'",con=other)
    reject('B10',"select pgadj.rebuild_graph('social','W64')",{'55P03'},con=other)
    assert val("execute cached_node")==old
    rows('commit')
    w=rebuild('W64',other)
    other.close()
    new=val('execute cached_node')
    assert old['block']==3 and new['block']==4 and new['edges']==old['edges']
    rows('begin;savepoint b')
    assert rebuild('C32')['layout']=='C32' and node(240)==old
    rows('rollback to b;commit')
    assert status()==w and val('execute cached_node')==new
    rows('deallocate cached_node')
    note('B10',prepared_before=old['block'],prepared_after=new['block'],savepoint_restored=w['generation'])
    drop()

def b01():
    vectors={
        'C32':[(99,1,99,0,1,8048),(100,2,0,0,2,128),
               (13107099,131071,99,0,131071,8048),(13107100,131072,0,1,0,128),
               (13500045,135001,45,1,3929,3728)],
        'W64':[(10092467,131072,0,1,0,128),(13500045,175326,20,1,44254,2208)]}
    for fmt,cases in vectors.items():
        reset([(x[0],400+i,str(x[0])) for i,x in enumerate(cases)],
              [(i+1,x[0],cases[i+1][0],7) for i,x in enumerate(cases[:-1])])
        rows("set pgadj.sparse_vectors='on'")
        build(fmt)
        rows("reset pgadj.sparse_vectors")
        assert sizes()==((cases[-1][1]+1)*8192,8192,8192)
        path=val('select pg_relation_filepath(node) from pgadj.registry')
        rows('checkpoint')
        # Fast restart closes buffers. Verify the files before dropping either segment.
        t.db.close()
        subprocess.run([t.ctl,'-w','-D',t.data,'stop','-m','fast'],check=True,stdout=subprocess.DEVNULL)
        checks=subprocess.check_output([t.ctl.with_name('pg_checksums'),'--check','-D',t.data],text=True,timeout=100)
        assert int(checks.split('Bad checksums:')[1].split()[0])==0
        subprocess.run([t.ctl,'-w','-D',t.data,'start','-l',t.log],check=True,stdout=subprocess.DEVNULL)
        t.db=t.connect()
        paths=[t.data/path,t.data/(path+'.1')]
        assert paths[0].stat().st_size==1<<30 and sum(p.stat().st_size for p in paths)==sizes()[0]
        for i,(vid,blk,slot,seg,inseg,off) in enumerate(cases):
            a=addr(vid,fmt)
            assert a==dict(block=blk,slot=slot,segment=seg,in_segment=inseg,
                           offset=off,file_offset=inseg*8192+off)
            n=node(vid)
            assert n['vid']==vid and n['block']==blk and n['slot']==slot and n['offset']==off
            assert n['label_id']==400+i and len(n['edges'])==(2 if 0<i<len(cases)-1 else 1)
            with paths[seg].open('rb') as f:
                f.seek(inseg*8192)
                raw=f.read(8192)
            assert struct.unpack_from('=I',raw,24)[0]==0x50474138
            assert struct.unpack_from('=I',raw,56)[0]==blk
            hi,lo,item,label=struct.unpack_from('=HHHH',raw,off)
            assert n['root_tid']==f'({hi*65536+lo},{item})' and label==400+i
            assert raw[off+8:off+32]==bytes(24)
            assert raw[8192-16+slot//8] & (1<<(slot%8))
            # Decode physical Inline values independently, including width and direction.
            k=4 if fmt=='C32' else 8
            for j,e in enumerate(n['edges']):
                pos=off+32+j*(2*k+8)
                nb,eid,bh,bl,it,td=struct.unpack_from('='+('II' if k==4 else 'QQ')+'HHHH',raw,pos)
                assert (nb,eid,f'({bh*65536+bl},{it})',td)==(e['neighbor'],e['eid'],e['root_tid'],14+(e['dir']=='IN'))
            note('B01',layout=fmt,vid=vid,address=a,tid=n['root_tid'],raw_label=label,edges=len(n['edges']))
        sizes0=sizes()
        allocated=sum(p.stat().st_blocks*512 for p in paths)
        drop()
        rows('checkpoint')
        assert all(not p.exists() for p in paths)
        note('B01',layout=fmt,sparse=True,sizes=sizes0,allocated=allocated,
             after_restart=len(cases),cleanup=True,checksum=checks.splitlines())

if __name__=='__main__':
    setup()
    b02();b03();b04();b05();b06();b07();b08();b09();b10();b01()
    assert set(t.events)=={f'B{i:02}' for i in range(1,11)}
    rows('drop extension pgadj cascade')
    assert not objects()
    (t.root/'build/node.json').write_text(json.dumps(t.events,indent=2,ensure_ascii=False))
    t.db.close()
