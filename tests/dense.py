"""Stage D correctness on a fresh PostgreSQL instance. No external data."""
import json,random
from pathlib import Path
import accept as t
from accept import rows,val,note,reject,connect,cluster,status,objects
from node import build,rebuild,drop,node,expand,sizes
from rxd import load,oracle

def setup():
    rows(Path('tests/fixture.sql').read_text())
    rows("""create function pgadj.dense_fault(oid,int,int) returns void as '$libdir/pgadj','pgadj_test_dense_fault'
            language c strict; revoke all on function pgadj.dense_fault(oid,int,int) from public""")
    rows("set statement_timeout='120s'")

def info(v=1,k=None):
    return val("select pgadj.dense_info('social',%s,%s)",(v,k))
def stats():
    return val("select pgadj.last_scan()")
def into(v,target,d='BOTH',k=None):
    return rows("""select neighbor,eid,type_id,dir,visible_tid::text
                    from pgadj.expand_into('social',%s,%s,%s,%s)""",(v,target,d,k))
def has(v,target,d='BOTH',k=None):
    return val("select pgadj.has_edge('social',%s,%s,%s,%s)",(v,target,d,k))

def mixed():
    return [(i,1,i+1,1 if i<=30 else 2 if i==31 else 3) for i in range(1,3532)]

def d01():
    data=mixed()
    random.Random(801).shuffle(data)
    load(data)
    for fmt in ('C32','W64'):
        build(fmt)
        table={}
        for kind in [1,2,3,4,None]:
            actual=expand(1,'OUT',kind)
            s=stats()
            assert actual==oracle(1,'OUT',kind)
            assert s['checks']==len(actual) and s['branches']==0
            if kind in [1,2,4]:assert not s['leaves']
            else:assert s['leaves']>1
            table[str(kind)]=s
        assert has(1,32,'OUT',2) and not has(1,32,'OUT',3)
        note('D01',layout=fmt,queries=table,sizes=sizes(),differences=0)
        drop()

def d02():
    for fmt,cap in [('C32',504),('W64',336)]:
        for n in [cap,cap+1,cap*4+17]:
            # A run of identical neighbor keys spanning multiple leaves.
            data=[(i,1,2 if i<7 else 4 if i>n-5 else 3,7) for i in range(1,n+1)]
            random.Random(802).shuffle(data)
            load(data)
            build(fmt)
            g=info(1,7)['groups'][0]
            assert g['height']==(1 if n==cap else 2)
            assert (g['root']==g['first']==g['last'])==(n==cap)
            allrows=oracle(1)
            assert expand(1)==allrows and stats()['branches']==0
            for nb in [1,2,3,4,5]:
                expected=[x for x in allrows if x[0]==nb]
                assert into(1,nb,'OUT',7)==expected
                if nb==3:
                    seek=stats()
                    assert seek['branches']==g['height']-1
                    if n>cap:assert seek['leaves']>=2
                assert has(1,nb,'OUT',7)==bool(expected)
                assert stats()['checks']==int(bool(expected))
                if nb in (2,3,4):
                    assert into(nb,1,'IN',7)==oracle(nb,'IN',7)
            note('D02',layout=fmt,n=n,group=g,parallel=n-11,seek=seek,misses=[1,5])
            drop()

def d03():
    # Two owners can share a small directory page, never a slot.
    load([(i,1 if i<=600 else 2,3,7) for i in range(1,1201)])
    build()
    a,b=node(1)['dense'],node(2)['dense']
    assert a[0]==b[0] and a[1]!=b[1]
    assert into(1,3)==oracle(1) and into(2,3)==oracle(2)
    note('D03',shared=[a,b],owner_isolated=True)
    drop()
    hi=13500045
    for fmt in ('C32','W64'):
        rows('truncate vertex,edge')
        rows("insert into vertex values(1,1),(2,1),(%s,2)",(hi,))
        # One direction pair per type plus one extra group. Some pairs
        # cross a directory leaf boundary. High VID is in segment .1.
        rows("""insert into edge select t*2,%s,1,t from generate_series(1,450) t
             union all select t*2+1,2,%s,t from generate_series(1,450) t
             union all select 1,%s,1,32767""",(hi,hi,hi))
        rows("set pgadj.sparse_vectors='on'")
        build(fmt)
        rows("reset pgadj.sparse_vectors")
        desc=info(hi)
        assert len(desc['groups'])>672 and desc['directories']==4
        assert expand(hi)==oracle(hi)
        deep=0
        for k in [*range(1,452),32766,32767]:
            got=expand(hi,'BOTH',k)
            scan=stats()
            assert got==oracle(hi,'BOTH',k)
            assert scan['directories']<=3
            if scan['directories']==3:deep+=1
        assert deep
        assert into(hi,1,'OUT',3)==oracle(hi,'OUT',3)
        assert into(hi,2,'IN',3)==oracle(hi,'IN',3)
        note('D03',layout=fmt,owner=hi,sparse_file_fixture=True,groups=len(desc['groups']),
             directory_pages=desc['directories'],lookups=453,cross_leaf_lookups=deep)
        drop()
        rows('checkpoint')

def d05():
    data=[]
    for owner,n in [(1,1400),(2,925),(3,35)]:
        for j in range(n):
            data.append((len(data)+1,owner,4+(j*owner)%503,5))
    random.Random(805).shuffle(data)
    load(data)
    for fmt in ('C32','W64'):
        build(fmt)
        checks=0
        for a,b in [(1,2),(2,1),(1,3),(3,2),(1,1),(1,1500)]:
            expected=rows("""select dst,count(*) filter(where src=%s),count(*) filter(where src=%s)
                  from edge where src in (%s,%s) group by dst
                  having bool_or(src=%s) and bool_or(src=%s) order by dst""",(a,b,a,b,a,b))
            for strategy in ('merge','seek','auto'):
                result=rows("select * from pgadj.common('social',%s,%s,5,'OUT',%s)",(a,b,strategy))
                assert result==expected,(a,b,strategy,len(expected),len(result))
                checks+=1
        assert not rows("select * from pgadj.common('social',1,2,5,'IN')")
        reject('D05',"select * from pgadj.common('social',1,2,5,'BOTH')",{'22023'})
        note('D05',layout=fmt,comparisons=checks,parallel_multiplicities=True)
        drop()

def d06():
    load([(i,1,i+1,3) for i in range(1,900)])
    faults=['cycle','early_end','leaf_owner','direction','branch_cycle','upper_key','level',
            'generation','dir_child','dir_key','first','last','physical']
    for fault,desc in enumerate(faults,1):
        if fault==9:
            load([(i,1,2,i) for i in range(1,521)])
        if fault==11:
            load([(i,1,i+1,3) for i in range(1,900)])
        rows("begin")
        build()
        g=info()['groups'][0]
        directory=node(1)['dense'][0]
        block=g['first'] if fault in (1,2,3,4,8) else g['root'] if fault in (5,6,7) else directory
        rows("select pgadj.dense_fault(dense,%s,%s) from pgadj.registry",(block,fault))
        reject('D06',"select pgadj.dense_info('social',1)",{'55000'})
        rows("rollback")
        assert not objects()
        note('D06',fault=desc,rollback=True)

def d07():
    load(mixed())
    rows('checkpoint')
    initial=build('C32')
    for stage in ['create','uncommitted','committed']:
        if stage!='create':rows('checkpoint')
        if stage=='uncommitted':
            reader=connect()
            rows("begin isolation level repeatable read",con=reader)
            assert val("select pgadj.has_edge('social',1,3011)",con=reader)
            rows("set lock_timeout='250ms'")
            reject('D07',"select pgadj.rebuild_graph('social','W64')",{'55P03'})
            rows("reset lock_timeout")
            rows("commit",con=reader)
            reader.close()
            dying=connect()
            rows("begin",con=dying)
            aborted=rebuild('W64',dying)
            rows("select pg_logical_emit_message(true,'pgadj_d','flush')")
        if stage=='committed':initial=rebuild('W64')
        redo=cluster('immediate')
        if stage=='uncommitted':
            dying.close()
            rows("checkpoint")
            pending=rows('select * from pgadj.recover_unpublished()')
            assert len(pending)==5 and all(x[0]==aborted['generation'] for x in pending)
            assert len(rows('select * from pgadj.recover_unpublished(true)'))==5
            rows("checkpoint")
            assert not rows('select * from pgadj.recover_unpublished()')
        assert status()==initial and expand(1)==oracle(1)
        assert into(1,3011)==[x for x in oracle(1) if x[0]==3011]
        group=info()['groups'][0]
        assert group['physical']==3500 and group['height']==2
        note('D07',phase=stage,redo=redo,generation=initial['generation'],group=group,validated=3531,
             reclaimed=5 if stage=='uncommitted' else 0)
    drop()

def d09():
    # Cross-direction loops, reciprocal and parallel edges; HOT before build.
    rows("alter table edge add column note text; alter table edge set (fillfactor=70)")
    data=[(i,1,1 if i<=550 else 2,4) for i in range(1,1101)]
    data.extend((1100+i,2,1,4) for i in range(1,21))
    load(data)
    old=connect()
    rows('begin isolation level repeatable read',con=old)
    root=val("select ctid::text from edge where eid=1",con=old)
    rows("update edge set note='new' where eid=1")
    build('W64')
    for direction in ['IN','OUT','BOTH']:
        for nb in [1,2]:
            assert into(1,nb,direction,4)==[x for x in oracle(1,direction,4) if x[0]==nb]
    pair=rows("select root_tid::text,visible_tid::text from pgadj.expand_into('social',1,1) where eid=1")[0]
    assert pair[0]==root and pair[1]!=root,(root,pair)
    rows("commit",con=old)
    old.close()
    rows('vacuum edge')
    assert len(into(1,1))==550 and len(into(1,2))==570
    assert has(1,1) and stats()['checks']==1
    note('D09',loops=550,other=570,hot=pair,after_vacuum=True,exists_checks=stats()['checks'])
    drop()

if __name__=='__main__':
    setup()
    d01();d02();d03();d05();d06();d07();d09()
    assert set(t.events)=={'D01','D02','D03','D05','D06','D07','D09'}
    rows("drop extension pgadj cascade")
    (t.root/'build/dense.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
