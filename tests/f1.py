"""0.8-F1. Exercise one dirty BFS iterator across representation changes."""
import io
import json
from collections import deque, defaultdict
import accept as t
from accept import rows,val,note
from node import build,rebuild,node,drop
from dense import stats
from vm import enable

def fixture():
    rows("""create extension pgadj; create extension pg_visibility;
        create table vertex(vid bigint primary key,label_id int not null) with(autovacuum_enabled=false);
        create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null)
          with(autovacuum_enabled=false);
        insert into vertex select i,1 from generate_series(1,64) i""")
    # Sorted type-1 OUT traversal visits 2..9 back-to-back in one BFS.
    # Dense with a partial last leaf, RXD, self-loop, empty, mixed
    # Dense + RXD, Dense + Inline, wrong type, then a small chain.
    data=[(1,k,1) for k in range(2,10)]
    data+=[(2,20,1)]*1153+[(3,k,1) for k in range(21,43)]+[(4,4,1)]
    data+=[(6,31+i%15,1) for i in range(570)]+[(6,k,2) for k in range(45,57)]
    data+=[(7,51,2)]*550+[(7,52,1),(8,53,3)]
    data+=[(k,k+1,1) for k in range(9,17)]+[(17,1,1),(17,1,1),(17,17,2)]
    with t.db.cursor() as c:
        c.copy_from(io.StringIO(''.join(f'{i}\t{u}\t{v}\t{k}\n' for i,(u,v,k) in enumerate(data,1))),'edge')
    assert rows('select src,dst,type_id from edge order by eid')==data
    for h in ('vertex','edge'):
        rows(f'vacuum (freeze, analyze, disable_page_skipping) {h}')
        assert not val(f"""select count(*) from {h} v left join pg_visibility_map('{h}') m
            on (v.ctid::text::point)[0]::bigint=m.blkno where m.all_visible is not true""")
    return data

def oracle(edges,start,limit,direction,kind):
    adj=defaultdict(list)
    for u,v,k in edges:
        if kind is not None and k!=kind:continue
        if direction!='IN':adj[u].append(v)
        if direction!='OUT' and (direction=='IN' or u!=v):adj[v].append(u)
    q=deque([start])
    depth={start:0}
    checked=0
    while q:
        u=q.popleft()
        if depth[u]>=limit:continue
        checked+=len(adj[u])
        for v in adj[u]:
            if v not in depth:
                depth[v]=depth[u]+1
                q.append(v)
    return sorted((v,d) for v,d in depth.items() if d),checked

def check(data,start,limit,direction,kind,vm):
    expected,edges=oracle(data,start,limit,direction,kind)
    got=rows("select * from pgadj.bfs('social',%s,%s,%s,%s)",(start,limit,direction,kind))
    s=stats()
    assert sorted(got)==expected,(start,limit,direction,kind,expected,got)
    assert not s['result_spilled'] and s['rows']==len(expected) and s['probes']==0
    assert s['edge_vm']==(edges if vm else 0) and s['edge_heap']==(0 if vm else edges)
    vertices=len(expected)+1 if limit else 0
    assert s['vertex_vm']==(vertices if vm else 0) and s['vertex_heap']==(0 if vm else vertices)
    return s

def exercise():
    data=fixture()
    for layout in ('C32','W64'):
        if layout=='C32':build(layout)
        else:rebuild(layout)
        enable()
        actual=[]
        for v in range(2,10):
            a=node(v)
            actual.append((bool(a['dense'][0]),bool(a['rxd'][0])))
        assert actual==[(True,False),(False,True),(False,False),(False,False),
                        (True,True),(True,False),(False,False),(False,False)],actual
        st=check(data,1,8,'OUT',1,True)
        assert st['leaves']>=5 and st['directories']>=3
        note('F1-01',layout=layout,routes=actual,stats=st)
        count=0
        for d in ('OUT','IN','BOTH'):
            for k in (1,None,3,2,4):
                for root in (1,2,4,5,6,7,20,51,64):
                    check(data,root,8,d,k,True)
                    count+=1
        note('F1-02',layout=layout,typed_and_untyped=count,loops_and_parallel_edges=True)
        for depth in (64,0,1,2,3,8,5,64):
            check(data,1,depth,'BOTH',None,True)
        note('F1-03',layout=layout,depths=[64,0,1,2,3,8,5,64])
        for flag in (False,True,False,True):
            enable(flag)
            for d,root in [('OUT',1),('BOTH',1),('IN',20),('IN',51)]:
                check(data,root,8,d,None,flag)
        note('F1-04',layout=layout,vm_transitions=4,checked=16)
    drop()
    (t.root/'build/f1.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
if __name__=='__main__':exercise()
