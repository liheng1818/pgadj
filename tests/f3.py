"""F3. Run only with tests/run.sh on a disposable PostgreSQL 18 instance."""
import json
from collections import defaultdict,deque
import accept as t
from accept import rows,val,note,reject,objects
from node import build,drop
from dense import setup,stats,info
from rxd import load
from vm import enable,vacuum,av

def fixture():
    setup()
    rows("""create extension pg_visibility;
        create function pgadj.fault(oid,int) returns void as '$libdir/pgadj','pgadj_test_fault' language c strict;
        create function pgadj.vm_probe(oid) returns bigint as '$libdir/pgadj','pgadj_test_vm_probe' language c strict;
        revoke all on all functions in schema pgadj from public;
        alter table vertex set (autovacuum_enabled=false);
        alter table edge set (autovacuum_enabled=false);
        set work_mem='8MB'""")

def frontier():
    for layout,slots in [('C32',100),('W64',77)]:
        for count in (31,32,7999,8200):
            load([(i,1,i+1,1) for i in range(1,count+1)])
            vacuum('vertex');vacuum('edge')
            build(layout)
            query="select * from pgadj.bfs('social',1,1,'OUT',1)"
            enable()
            expected=[(i,1) for i in range(2,count+2)]
            assert rows(query)==expected
            s=stats()
            pages=sum(len({i//slots for i,d in expected[j:j+8192]}) for j in range(0,count,8192))
            assert s['terminal_pages']==(0 if count<32 else pages),s
            assert s['terminal_rows']==(0 if count<32 else count)
            assert s['vertex_vm']==count+1 and s['edge_vm']==count
            if count==7999:
                rows("set work_mem='64kB'")
                assert rows(query)==expected and not stats()['terminal_rows']
                rows("set work_mem='8MB'")
            if count==8200:
                enable(False)
                assert rows(query)==expected
                assert stats()['vertex_heap']==count+1 and stats()['edge_heap']==count
            note('F3-01',layout=layout,vertices=count,pages=s['terminal_pages'],fifo=True,
                 low_memory_fallback=count==7999,heap_only=count==8200)
            drop()

def oracle(edges,d,typ):
    adj=defaultdict(list)
    for eid,x,y,k in edges:
        if typ and typ!=k:continue
        if d!='IN':adj[x].append((k,0,y,eid))
        if d!='OUT' and (x!=y or d=='IN'):adj[y].append((k,1,x,eid))
    q=deque([(1,0)])
    seen={1}
    result=[]
    visits=0
    while q:
        v,depth=q.popleft()
        if depth==3:continue
        for _,_,u,_ in sorted(adj[v]):
            visits+=1
            if u not in seen:
                seen.add(u)
                result.append((u,depth+1))
                q.append((u,depth+1))
    return result,visits

def runs():
    # A sparse group before and after Dense, many equal keys at leaf
    # boundaries, two directions, a self-loop, holes and a second layer.
    data=[(1,i,1) for i in range(14,37)]+[(1,2,2)]*1010+[(1,i,2) for i in range(37,674)]
    data += [(i,1,2) for i in range(40,420)]+[(1,1,2),(1,3,3),(5,1,3),(2,900,1)]
    data += [(i,1000+i,1) for i in range(37,290)]+[(1,500,5)]*512
    for layout in ['C32','W64']:
        start=2**40 if layout=='W64' else 2**31
        edges=[(start+i,*e) for i,e in enumerate(data)]
        load(edges)
        vacuum('vertex');vacuum('edge')
        rows("update edge set type_id=type_id where eid=%s",(start+28,))
        rows("update vertex set prop='change' where vid=11")
        build(layout)
        cases=0
        for d in ['OUT','IN','BOTH']:
            for k in [None,1,2,3,4,5]:
                want,examined=oracle(edges,d,k)
                for vm in [False,True]:
                    enable(vm)
                    ans=rows("select * from pgadj.bfs('social',1,3,%s,%s)",(d,k))
                    assert ans==want,(layout,d,k,ans[:3],want[:3])
                    s=stats()
                    assert s['edge_vm']+s['edge_heap']==examined
                    assert s['vertex_vm']+s['vertex_heap']==len(want)+1
                    if not vm:assert not s['edge_vm'] and not s['vertex_vm']
                    if vm and d=='BOTH' and k is None:
                        assert min(s['edge_heap'],s['vertex_heap'],s['edge_vm'],s['vertex_vm'])>0,s
                        assert s['leaves']>3 and s['directories']
                    cases+=1
        note('F3-02',layout=layout,cases=cases,mixed_vm=True,ordered=True)
        drop()

def faults():
    # Root is on a different NODE page. Corrupt only the terminal page.
    enable(False)
    load([(i,201,i,1) for i in range(1,45)])
    for fault in [6,8,11,12,13]:
        rows('begin');build()
        rows('select pgadj.fault(node,%s) from pgadj.registry',(fault,))
        reject('F3-03',"select * from pgadj.bfs('social',201,1,'OUT',1)",{'55000'})
        rows('rollback')
        assert not objects()
    load([(i,1,i+1,3) for i in range(1,1101)])
    for fault in [1,2,3,4,8]:
        rows('begin');build()
        leaf=info()['groups'][0]['first']
        rows('select pgadj.dense_fault(dense,%s,%s) from pgadj.registry',(leaf,fault))
        reject('F3-03',"select * from pgadj.bfs('social',1,1,'OUT',3)",{'55000'})
        rows('rollback')
        assert not objects()
    build()
    assert val("select count(*) from pgadj.bfs('social',1,1,'OUT',3)")==1100
    drop()
    note('F3-03',rolled_back=10,clean_rebuild=True)

def map_boundary():
    # Real 256 MiB heap with one plain tuple per page, two visibility pages.
    rows("""create unlogged table probe(i int,p text) with(autovacuum_enabled=false);
        alter table probe alter column p set storage plain;
        insert into probe select i,repeat('a',4200) from generate_series(0,32688) i""")
    blocks=val("select pg_relation_size('probe')/8192")
    assert blocks==32689
    visible=[]
    for phase in ('empty','full','partial','restored'):
        if phase in ('full','restored'):vacuum('probe')
        if phase=='partial':
            rows('update probe set p=p where i in (0,1,3,5,32669,32671,32672,32675,32680)')
        blocks=val("select pg_relation_size('probe')/8192")
        hits=val("select pgadj.vm_probe('probe'::regclass)")
        assert hits==2*av('probe')
        if phase=='empty':assert not hits
        elif phase=='partial':assert 0<hits<2*blocks
        else:assert hits==2*blocks
        visible.append([phase,blocks,hits])
    rows('drop table probe')
    note('F3-04',map_switches=True,checked=2*sum(x[1] for x in visible),phases=visible)

if __name__=='__main__':
    fixture()
    frontier()
    runs()
    faults()
    map_boundary()
    (t.root/'build/f3.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
