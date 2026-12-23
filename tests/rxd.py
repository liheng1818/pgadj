"""C-stage acceptance, only on tests/run.sh's new private PG18 cluster."""
import accept as t
from accept import rows,val,note,reject,connect,cluster,status,objects
from node import build,rebuild,drop,node,expand,sizes
from psycopg2.extras import execute_values
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from threading import Barrier
import random,json,struct
from collections import Counter

classes=(128,192,256,384,512,768,1024,1536,2048)
def setup():
    rows(Path('tests/fixture.sql').read_text())
    rows("""create function pgadj.test_pool(oid,int,int,int,int,int) returns int[]
            as '$libdir/pgadj','pgadj_test_pool' language c strict;
            create function pgadj.xd_fault(oid,int) returns void
            as '$libdir/pgadj','pgadj_test_xd_fault' language c strict;
            revoke all on all functions in schema pgadj from public""")
    settings=dict(rows("select name,setting from pg_settings where name in ('server_version','block_size','segment_size','data_checksums','fsync','full_page_writes','synchronous_commit','autovacuum')"))
    assert all(settings[k]=='on' for k in ('fsync','synchronous_commit','full_page_writes','data_checksums'))
    note('C01',settings=settings)

def load(edges):
    rows('truncate vertex,edge')
    hi=max(max(a,b) for _,a,b,_ in edges)
    rows("insert into vertex select i,1,i::text from generate_series(1,%s) i",(hi,))
    with t.db.cursor() as c:
        execute_values(c,"insert into edge values %s",edges,page_size=500)

def oracle(v,d='BOTH',kind=None):
    return rows("""select neighbor,eid,type_id,dir,root from
               (select dst neighbor,eid,type_id,'OUT' dir,ctid::text root from edge where src=%s
                union all select src,eid,type_id,'IN',ctid::text from edge where dst=%s
                  and (src<>dst or %s<>'BOTH')) q
                where (%s='BOTH' or dir=%s) and (%s is null or type_id=%s)
                order by type_id,dir desc,neighbor,eid""",(v,v,d,d,d,kind,kind))

def example():
    return [(i,1,i+1,1 if i<=30 else 2 if i==31 else 3) for i in range(1,132)]

def c01():
    for fmt,stride in [('C32',16),('W64',24)]:
        cases=[]
        edges=[]
        target=100
        for width in classes:
            for used in (width-8,width,width+8):
                n,ng=next((n,g) for n in range(4,130) for g in range(1,n+1)
                          if 16+8*g+stride*n==used)
                vid=len(cases)+1
                cases.append((vid,n,ng,used))
                for j in range(n):
                    target+=1
                    edges.append((len(edges)+1,vid,target,1+j%ng))
        for vid in [28,29]:
            for j in range(3 if vid==28 else 4):
                target+=1
                edges.append((len(edges)+1,vid,target,1))
        random.Random(801).shuffle(edges)
        load(edges)
        build(fmt)
        assert node(28)['rxd']==[0,0,0] and node(29)['slot_bytes']==128
        evidence=[]
        for v,n,g,used in cases:
            x=node(v)
            assert len(x['edges'])==n and expand(v)==oracle(v)
            if used<=2048:
                assert x['slot_bytes']==next(w for w in classes if w>=used)
                assert x['used']==used and x['groups']==g and x['dense_groups']==0
            else:
                assert x['dense_groups']==1
                rem=n-(n+g-1)//g
                expected=16+(g-1)*8+rem*stride if rem>3 else 0
                assert x['used']==expected
            evidence.append([used,x['slot_bytes'],x['used'],x['dense_groups']])
        assert {e[1] for e in evidence}>=set(classes)
        note('C01',layout=fmt,threshold=[3,4],cases=evidence,columns=['input_bytes','slot','used','dense_groups'],sizes=sizes())
        drop()

def c02():
    edges=[(9,1,1,1),(10,1,2,2),(11,1,2,2),(12,2,1,2),(13,2,1,3)]
    edges.extend((100+i,i+2 if i%2 else 1,1 if i%2 else i+2,1+i%11) for i in range(1,35))
    random.Random(802).shuffle(edges)
    load(edges)
    for fmt in ['C32','W64']:
        build(fmt)
        assert node(1)['groups']>6
        checks=0
        for v in (1,2,3):
            for kind in (None,*range(1,13)):
                for d in ['BOTH','IN','OUT']:
                    assert expand(v,d,kind)==oracle(v,d,kind),(v,d,kind)
                    checks+=1
        assert sum(x[1]==9 for x in expand(1))==1
        assert {x[1] for x in expand(1,'OUT',2)}.issuperset([10,11])
        note('C02',layout=fmt,groups=node(1)['groups'],lookups=checks,differences=0)
        drop()

def c03():
    load(example())
    build('W64')
    z=node(1)
    assert (len(z['edges']),z['slot_bytes'],z['used'],z['groups'],z['dense_groups'])==(131,1024,776,2,1)
    assert [len(expand(1,'OUT',k)) for k in (1,2,3)]==[30,1,100]
    assert expand(1)==oracle(1)
    assert all(node(i)['rxd']==node(i)['dense']==[0,0,0] for i in range(2,133))
    rows('checkpoint')
    # Decode on-disk slots independently of extension code.
    paths=rows("select pg_relation_filepath(rxd),pg_relation_filepath(dense) from pgadj.registry")[0]
    def slot(path,ref):
        with (t.data/path).open('rb') as f:
            f.seek(ref[0]*8192)
            page=f.read(8192)
        w=struct.unpack_from('=I',page,52)[0]
        start=128+ref[1]*w
        return page[start:start+w]
    data=slot(paths[0],z['rxd'])
    assert len(data)==1024 and struct.unpack_from('=QHHHH',data)==(1,1,2,31,776)
    assert struct.unpack_from('=8H',data,16)==(2,32,30,24,4,752,1,24)
    assert data[776:]==bytes(248)
    d=slot(paths[1],z['dense'])
    td,root,first,last,count=struct.unpack_from('=IIIIQ',d,16)
    assert td==6 and root==first==last and count==100
    note('C03',layout='W64',input_bytes=3184,used=z['used'],slot=z['slot_bytes'],sparse=[30,1],
         dense_type=td//2,dense_count=count,rxd_ref=z['rxd'],dense_ref=z['dense'],sizes=sizes(),raw_verified=True)
    drop()
    for i,f in enumerate(['wrong_owner','stale_generation','groups','items','used','offset','count',
                           'stride','duplicate_type','free_slot','width','page_generation','store',
                           'overlap','wrong_leaf_owner','padding','payload_type'],1):
        rows("begin")
        build('W64')
        rows('select pgadj.xd_fault('+('dense' if i==15 else 'rxd')+',%s) from pgadj.registry',(i,))
        reject('C03',"select pgadj.node('social',1)",{'55000'})
        rows('rollback')
        assert not objects()
        note('C03',fault=f,rollback=True)

def c04():
    rows("""create table public.pgadj_scratch_pool(m bigint) using pgadj_store;
        select pgadj._initialize('public.pgadj_scratch_pool'::regclass,987654321,987654322,2,1,10000,0::oid)""")
    def op(action,owner,ref=(0,0,0),conn=None):
        return val("select pgadj.test_pool('public.pgadj_scratch_pool'::regclass,%s,%s,%s,%s,%s)",
                   (action,owner,*ref),conn)
    barrier=Barrier(4)
    def worker(i):
        c=connect()
        try:
            barrier.wait(timeout=10)
            return [(v,op(0,v,conn=c)) for v in range(i+1,129,4)]
        finally:c.close()
    with ThreadPoolExecutor(max_workers=4) as ex:
        refs=dict(x for worker_out in ex.map(worker,range(4)) for x in worker_out)
    assert len(set(tuple(r[:2]) for r in refs.values()))==128
    assert Counter(r[0] for r in refs.values())=={1:63,2:63,3:2}
    for owner,ref in refs.items():
        assert op(1,owner,ref)==ref
    v=next(i for i,r in refs.items() if r[:2]==[1,0])
    old=refs[v]
    c=connect()
    rows('begin',con=c)
    op(1,v,old,c)
    rows("set lock_timeout='250ms'")
    reject('C04',f"select pgadj.test_pool('pgadj_scratch_pool'::regclass,2,{v},1,0,1)",{'55P03'})
    assert op(1,v,old,c)==old
    rows('commit',con=c)
    c.close()
    rows("reset lock_timeout")
    op(2,v,old)
    new=op(0,v)
    assert new==[1,0,2]
    reject('C04',f"select pgadj.test_pool('pgadj_scratch_pool'::regclass,1,{v},1,0,1)",{'55000'})
    op(3,v,new)  # precondition next allocation at the final generation
    final=op(0,v)
    assert final==[1,0,65535]
    op(2,v,final)
    after=op(0,999)
    assert after[:2]!=[1,0]
    note('C04',connections=4,unique=128,capacity=[63,63,2],old=old,new=new,final=final,after=after,quarantined=True)
    rows('drop table public.pgadj_scratch_pool')

def c05():
    # Both directions of type 7 exceed the sparse budget together. Type 8 remains local.
    data=[(i,1,i+1,7) if i<=70 else (i,i+1,1,7) for i in range(1,141)]
    for fmt in ['C32','W64']:
        for other in (2,6):
            load(data+[(200+i,1,142+i,8) for i in range(other)])
            build(fmt)
            center=node(1)
            assert center['dense_groups']==2 and bool(center['rxd'][0])==(other>3)
            assert all(node(i)['dense']==node(i)['rxd']==[0,0,0] for i in (2,72,141,142))
            for d in ('IN','OUT','BOTH'):
                for k in (None,7,8): assert expand(1,d,k)==oracle(1,d,k)
            assert len(expand(1,'IN',7))==len(expand(1,'OUT',7))==70
            note('C05',layout=fmt,other=other,dense_groups=2,incoming=70,outgoing=70,
                 sparse_class=center['slot_bytes'],peer='Inline')
            drop()


def c06():
    # Same byte size for two types. The smaller type_id moves first.
    base=[(i,1,i+1,9 if i<=50 else 2) for i in range(1,101)]
    for seed in [18,99]:
        data=base.copy()
        random.Random(seed).shuffle(data)
        load(data)
        build('W64')
        center=node(1)
        assert center['groups']==center['dense_groups']==1 and center['used']==1224
        assert expand(1)==oracle(1)
        rows('checkpoint')
        path=t.data/val('select pg_relation_filepath(dense) from pgadj.registry')
        with path.open('rb') as f:
            f.seek(center['dense'][0]*8192+128+16)
            assert struct.unpack('=I',f.read(4))[0]==4
        note('C06',seed=seed,tie=[2,9],moved=2,remaining=9)
        drop()
    data=base+[(i,1,i+1,10) for i in range(101,166)]
    load(data)
    build('W64')
    assert node(1)['dense_groups']==2 and node(1)['used']==1224 and expand(1)==oracle(1)
    note('C06',repeat_migration=True,dense_groups=2,retained=50)
    drop()

def c08():
    rows("set work_mem='64kB'")
    data=[(6*(i-1)+j,i,1+(i+j-1)%1000,j) for i in range(1,1001) for j in range(1,7)]
    random.Random(808).shuffle(data)
    load(data)
    expected=rows("""select src,dst,eid,type_id,'OUT',ctid::text from edge
                  union all select dst,src,eid,type_id,'IN',ctid::text from edge order by 1,2,3,4,5,6""")
    assert len(expected)==12000
    for fmt in ('C32','W64'):
        offset=t.log.stat().st_size
        build(fmt)
        actual=rows("""select v.vid,x.neighbor,x.eid,x.type_id,x.dir,x.visible_tid::text from vertex v
                       cross join lateral pgadj.expand('social',v.vid) x order by 1,2,3,4,5,6""")
        assert actual==expected
        raw=[x.split('LOG:')[-1].strip() for x in t.log.read_text()[offset:].splitlines()
             if 'pgadj sorted incidences=12000' in x]
        assert len(raw)==1 and 'space=Disk' in raw[0],raw
        note('C08',layout=fmt,sort=raw[0],settings='work_mem=64kB',incidences=len(actual),
             mismatches=0,sizes=sizes())
        drop()
    rows("reset work_mem")

def c09():
    # Multiple root pages, sparse slot pages, Dense directories and leaves.
    data=[]
    for i in range(1,11):
        for j in range(1,132):
            data.append((len(data)+1,i,10+(i-1)*131+j,1 if j<=30 else 2 if j==31 else 3))
    load(data)
    expected=rows("""select src,dst,eid,type_id,'OUT',ctid::text from edge
                  union all select dst,src,eid,type_id,'IN',ctid::text from edge order by 1,2,3,4,5,6""")
    def verify():
        actual=rows("""select v.vid,x.neighbor,x.eid,x.type_id,x.dir,x.visible_tid::text from vertex v
                       cross join lateral pgadj.expand('social',v.vid) x order by 1,2,3,4,5,6""")
        assert actual==expected and len(actual)==2620
        return len(actual)
    rows("checkpoint")
    old=build('W64')
    redo=cluster('immediate')
    assert status()==old and sizes()==(19*8192,3*8192,12*8192)
    note('C09',phase='committed',redo=redo,sizes=sizes(),generation=old['generation'],validated=verify())
    rows('checkpoint')
    other=connect()
    rows('begin',con=other)
    newer=rebuild('C32',other)
    files=val("select file_ids[3:7]::text[] from pgadj.registry",con=other)
    assert len(node(10,other)['edges'])==131
    rows("select pg_logical_emit_message(true,'pgadj_c','flush')")
    redo=cluster('immediate')
    other.close()
    rows("checkpoint")
    assert status()==old
    pending=rows("select * from pgadj.recover_unpublished()")
    assert len(pending)==5 and {str(x[1]) for x in pending}==set(files), (pending,files)
    assert all(t._file_rows()[f]>8192 for f in files[2:])
    rows('begin')
    assert len(rows("select * from pgadj.recover_unpublished(true)"))==5
    rows('rollback')
    assert pending==rows("select * from pgadj.recover_unpublished()")
    assert len(rows("select * from pgadj.recover_unpublished(true)"))==5
    rows('checkpoint')
    assert not set(files).intersection(t._file_rows()) and not rows("select * from pgadj.recover_unpublished()")
    note('C09',phase='uncommitted',redo=redo,restored=old['generation'],discarded=newer['generation'],
         reclaimed=5,rollback=True,validated=verify())
    newer=rebuild('C32')
    redo=cluster('immediate')
    assert status()==newer
    note('C09',phase='switched',redo=redo,sizes=sizes(),generation=newer['generation'],validated=verify())
    drop()

def c10():
    # No multi-leaf group yet. A narrowing failure must preserve the C32 image.
    data=[(i,1,i+1,1) for i in range(1,338)]
    load(data)
    a=build('C32')
    assert len(expand(1))==337
    reject('C10',"select pgadj.rebuild_graph('social','W64')",{'55000'})
    assert status()==a and expand(1)==oracle(1)
    drop()
    # Right up to the one-leaf limit. The next incidence must not disappear.
    for fmt,cap in [('C32',504),('W64',336)]:
        data=[(i,1,i+1,2) for i in range(1,cap+2)]
        load(data[:-1])
        build(fmt)
        assert expand(1)==oracle(1) and len(expand(1))==cap
        drop()
        load(data)
        reject('C10',f"select pgadj.create_graph_index('social','vertex','edge','{fmt}')",{'55000'})
        assert not objects() and not rows("select * from pgadj.registry")
        note('C10',layout=fmt,leaf_capacity=cap,overflow=cap+1,published=0)
    load(example())
    rows('begin')
    build('W64')
    paths=[t.data/x[4] for x in objects()]
    assert len(paths)==5
    rows("rollback")
    rows("checkpoint")
    assert not objects() and all(not path.exists() for path in paths)
    note('C10',rolled_back_files=len(paths))

def c11():
    # Each class fills exactly one physical RXD page, then rolls over.
    for fmt,stride in [('C32',16),('W64',24)]:
        edges=[]
        cases=[]
        center=0
        target=500
        for w in classes:
            count=8064//w
            n,g=next((n,g) for n in range(4,130) for g in range(1,n+1) if 16+8*g+n*stride==w)
            start=center+1
            for i in range(count+1):
                center+=1
                for j in range(n):
                    target+=1
                    edges.append((len(edges)+1,center,target,1+j%g))
            cases.append((w,start,center,count))
        load(edges)
        build(fmt)
        for w,start,end,count in cases:
            refs=[node(i)['rxd'] for i in range(start,end+1)]
            assert [r[1] for r in refs]==list(range(count))+[0]
            assert len({r[0] for r in refs[:-1]})==1 and refs[-1][0]!=refs[0][0]
            assert expand(end)==oracle(end)
        assert sizes()[1]==19*8192 and sizes()[2]==8192
        note('C11',layout=fmt,capacities=[x[3] for x in cases],data_pages=18,sizes=sizes())
        drop()

if __name__=='__main__':
    setup()
    c01();c02();c03();c04();c05();c06();c08();c09();c10();c11()
    assert set(t.events)=={f'C{i:02}' for i in range(1,12) if i!=7}
    rows("drop extension pgadj cascade")
    assert not objects()
    (t.root/'build/rxd.json').write_text(json.dumps(t.events,indent=2,ensure_ascii=False))
    t.db.close()
