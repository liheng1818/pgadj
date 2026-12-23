"""Heap visibility experiments on a newly initialized PG18. No write bypass."""
from collections import defaultdict,deque
import threading,time,json
import psycopg2
import accept as t
from accept import rows,val,note,connect,reject
from node import build,drop,rebuild
from dense import stats

def vacuum(h):
    rows('vacuum (analyze) '+h)
def av(h):
    return val('select all_visible from pg_visibility_map_summary(%s)',(h,))
def enable(on=True):
    rows('set pgadj.enable_vm='+('on' if on else 'off'))
def check(sql,expected,vm,heap,mode='vm'):
    got=rows(sql)
    assert got==expected,(sql,got[:3],expected[:3])
    s=stats()
    assert (s['vertex_vm'],s['edge_vm'])==vm and (s['vertex_heap'],s['edge_heap'])==heap,s
    assert s['visibility']==mode and s['checks']==s['edge_heap'],s
    return s

def setup():
    rows("""create extension pgadj; create extension pg_visibility;
        create table vertex(vid bigint primary key,label_id int not null,p text) with (fillfactor=65,autovacuum_enabled=false);
        create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,p text)
             with (fillfactor=65,autovacuum_enabled=false);
        insert into vertex select i,1,'a' from generate_series(1,2500) i;
        insert into edge select i,1,i+1,1,'a' from generate_series(1,1800) i;
        insert into edge select i+1800,2,100+i,2,'a' from generate_series(1,30) i;
        insert into edge values (1831,3,4,3,'a'),(1832,4,5,3,'a'),(1833,5,6,3,'a'),
         (1834,6,7,3,'a'),(1835,7,8,3,'a'),(1836,8,9,3,'a'),(1837,9,10,3,'a'),
         (1838,10,3,3,'a'),(1839,4,3,3,'a'),(1840,3,4,3,'a'),(1841,5,5,3,'a')""")
    assert val('show pgadj.enable_vm')=='off'

walk="select neighbor,eid,type_id,dir from pgadj.walk('social',1,'OUT',1) order by eid"
expect=[(i+1,i,1,'OUT') for i in range(1,1801)]

def independent():
    assert av('vertex')==av('edge')==0
    build()
    enable()
    cases=[]
    for phase,hits,fetch in [('empty',(0,0),(1,1800)),('edge-only',(0,1800),(1,0)),('both',(1,1800),(0,0))]:
        if phase!='empty':vacuum('edge' if phase=='edge-only' else 'vertex')
        cases.append(dict(phase=phase,av=[av('vertex'),av('edge')],stats=check(walk,expect,hits,fetch)))
    enable(False)
    cases.append(dict(phase='disabled',stats=check(walk,expect,(0,0),(1,1800),'heap')))
    enable()
    note('VM01',cases=cases)
    drop()

def hot():
    # Actual HOT changes while unbound. A second session pins the old versions.
    old=connect()
    rows('begin isolation level repeatable read',con=old)
    val('select pg_current_snapshot()::text',con=old)
    roots=[val('select ctid::text from '+h+' where '+key+'=1')
           for h,key in [('vertex','vid'),('edge','eid')]]
    rows("update edge set p='b' where eid=1")
    assert not val("select all_visible from pg_visibility_map('edge',0)")
    dirty=val("select count(*) from edge where ctid < '(1,1)'::tid and src=1")
    assert 0<dirty<1800
    build()
    # Both relations have block zero. Their VM decisions must stay separate.
    v_only=check(walk,expect,(1,1800-dirty),(0,dirty))
    drop()
    rows("update vertex set p='b' where vid=1")
    build('W64')
    assert not val("select all_visible from pg_visibility_map('vertex',0)")
    partial=check(walk,expect,(0,1800-dirty),(1,dirty))
    now=[val('select ctid::text from '+h+' where '+key+'=1') for h,key in [('vertex','vid'),('edge','eid')]]
    assert all(a!=b for a,b in zip(roots,now))
    exact="select root_tid::text,visible_tid::text from pgadj.expand_into('social',1,2,'OUT',1)"
    check(exact,[(roots[1],now[1])],(0,0),(1,1),'exact')
    assert val("select pgadj.node('social',1)->>'visible_tid'")==now[0]
    assert val("select p from edge where eid=1",con=old)=='a'
    assert val("select p from edge where eid=1")=='b'
    reject('E02',"select pgadj.degree('social',1)",['P0002','55000'],old)
    rows('rollback',con=old)
    old.close()
    vacuum('edge');vacuum('vertex')
    full=check(walk,expect,(1,1800),(0,0))
    check(exact,[(roots[1],now[1])],(0,0),(1,1),'exact')
    check("select * from pgadj.walk_into('social',1,2,'OUT',1)",[expect[0]],(1,1),(0,0))
    note('E02',roots=roots,visible=now,dirty_edges=dirty,vertex_only=v_only,partial=partial,
         vacuum=full,exact_tid_before_after=True,updates='HOT before binding only')

def paths():
    data=rows('select src,dst,eid,type_id from edge')
    num=0
    for fmt in ['W64','C32']:
        if fmt=='C32':rebuild('C32')
        for d in ['BOTH','IN','OUT']:
            for kind in [None,1,2,3,4]:
                graph=defaultdict(list)
                for u,v,e,k in data:
                    if kind and kind!=k:continue
                    if d!='IN':graph[u].append((v,e,k,'OUT'))
                    if d!='OUT' and (u!=v or d=='IN'):graph[v].append((u,e,k,'IN'))
                for vid in [1,2,3,5,2500,2501]:
                    exp=sorted(graph[vid])
                    args=(vid,d,kind)
                    run=rows("select * from pgadj.walk('social',%s,%s,%s)",args)
                    s=stats()
                    assert sorted(run)==exp and s['edge_heap']==s['vertex_heap']==0
                    assert s['edge_vm']==len(exp) and s['vertex_vm']==int(vid<=2500)
                    assert val("select pgadj.degree('social',%s,%s,%s)",args)==len(exp)
                    for goal in [4,5]:
                        hits=[x for x in exp if x[0]==goal]
                        a=(vid,goal,d,kind)
                        assert sorted(rows("select * from pgadj.walk_into('social',%s,%s,%s,%s)",a))==hits
                        assert val("select pgadj.has_edge('social',%s,%s,%s,%s)",a)==bool(hits)
                        assert stats()['edge_vm']==int(bool(hits))
                    num+=1
                for start in [3,5,2500,2501]:
                    seen={start:0}
                    q=deque([start])
                    while q:
                        u=q.popleft()
                        if seen[u]>=7:continue
                        for v,*_ in graph[u]:
                            if v not in seen:
                                seen[v]=seen[u]+1
                                q.append(v)
                    got=rows("select * from pgadj.bfs('social',%s,7,%s,%s)",(start,d,kind))
                    s=stats()
                    assert sorted(got)==sorted((v,n) for v,n in seen.items() if v!=start)
                    assert s['vertex_vm']==(len(seen) if start<=2500 else 0) and not s['edge_heap'] and not s['vertex_heap']
    assert len(rows("select * from pgadj.bfs('social',3,7,'OUT',3)"))==7
    assert not rows("select * from pgadj.bfs('social',3,0)")
    reject('VM02',"select * from pgadj.bfs('social',3,65)",['22023'])
    note('VM02',topology_oracles=num,bfs_oracles=120,max_depth=7,loops=True,parallel=True,cycle=True)
    # A new reader with the switch enabled exercises snapshot and guard checks.
    c=connect()
    rows("set pgadj.enable_vm=on; begin isolation level repeatable read",con=c)
    assert val("select pgadj.degree('social',1,'OUT',1)",con=c)==1800
    assert val("select pgadj.last_scan()->>'edge_heap'",con=c)=='0'
    rows("set lock_timeout='125ms'")
    reject('VM03',"select pgadj.rebuild_graph('social')",['55P03'])
    rows("set lock_timeout='5s'")
    assert val("select pgadj.degree('social',1,'OUT',1)",con=c)==1800
    rows("commit",con=c)
    c.close()
    before=t.status()['generation']
    rows("begin")
    rebuild('W64')
    assert val("select pgadj.degree('social',1,'OUT',1)")==1800
    rows("rollback")
    assert t.status()['generation']==before
    s=check(walk,expect,(1,1800),(0,0))
    note('VM03',rollback=True,generation=before,after=s)

def safety():
    for q in ["update edge set p='c' where eid=1","delete from vertex where vid=1",
              "alter table vertex enable row level security","alter table edge disable trigger pgadj_frozen"]:
        reject('VM04',q,['55000'])
    rows("begin isolation level serializable")
    reject('VM04',"select * from pgadj.walk('social',1)",['0A000'])
    rows("rollback")
    rows("create role limited; grant usage on schema pgadj to limited; grant execute on all functions in schema pgadj to limited; set role limited")
    reject('VM04',"select pgadj.degree('social',1)",['42501'])
    reject('VM04',"select pgadj.last_scan()",['42501'])
    rows("reset role")
    check(walk,expect,(1,1800),(0,0))
    redo=t.cluster('immediate')
    enable()
    s=check(walk,expect,(1,1800),(0,0))
    check("select count(*) from pgadj.expand('social',1,'OUT',1)",[(1800,)],(0,0),(1,1800),'exact')
    note('VM04',redo=redo,after=s)
    drop()

def stale_statement():
    # Pause a READ COMMITTED statement *after* its snapshot is established.
    # A volatile binding lookup can already see a newly built generation.
    rows("""create function public.wait_for_build() returns text language plpgsql volatile as $$
        begin perform pg_advisory_xact_lock(80821);return 'social';end $$""")
    c=connect()
    rows("set statement_timeout='60s'; set lock_timeout='50s';set pgadj.enable_vm=on",con=c)
    result=[]
    def read():
        try:
            result.append(val("select pgadj.degree(public.wait_for_build(),1,'OUT',1)",con=c))
        except psycopg2.Error as e:
            result.append(e.pgcode)
    rows("select pg_advisory_lock(80821)")
    th=threading.Thread(target=read)
    th.start()
    try:
        for _ in range(200):
            if val("select exists(select from pg_locks where locktype='advisory' and pid=%s and not granted)",(c.get_backend_pid(),)):break
            time.sleep(.01)
        else:raise AssertionError('reader did not acquire its snapshot')
        build()
    finally:
        rows("select pg_advisory_unlock(80821)")
        th.join(60)
    assert result in (['55000'],['P0002']),result
    assert val("select pgadj.degree('social',1,'OUT',1)",con=c)==1800
    c.close()
    note('VM05',stale_rejected=result[0],fresh=1800)
    drop()

if __name__=='__main__':
    setup();independent();hot();paths();safety();stale_statement()
    (t.root/'build/vm.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
