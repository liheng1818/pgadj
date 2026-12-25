"""Run on a fresh private cluster with tests/l5/small.sh. Logged heaps, real commits."""
import json, os, time, statistics, sys
from pathlib import Path
import psycopg2

assert __debug__
version=sys.argv[1]
assert version in ('I','J')
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def run(sql,args=None,cur=c):
    cur.execute(sql,args)
    return cur.fetchall() if cur.description else []
assert run("show data_directory")==[(os.environ["PGDATA"],)]
for key in ("fsync","synchronous_commit","full_page_writes"):
    assert run("show "+key)==[("on",)]
run("""create extension pgadj;load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout=direct;
create table v(vid bigint primary key,label_id int not null,id bigint unique,ts bigint,fn text,ln text);
create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,ts bigint,pgadj_props jsonb);
insert into v select i,1,i,i,'User','Name' from generate_series(1,10500)i;
insert into e select 10000*a+j,a,20+j,1,100+j from (values(1,2),(2,24),(3,160),(4,256),(5,3000)) as t(a,n),
lateral generate_series(1,n) j;
insert into e select 60000+j,5,20+j,2,100+j from generate_series(1,2000)j;
insert into e select 70000+j,5,20+j,3,100+j from generate_series(1,8)j;
create index by_time on v(ts)""")
run("vacuum(freeze,analyze) v")
run("vacuum(freeze,analyze) e")
run("""select pgadj._build('lab','v'::regclass,'e'::regclass,null,'C32',1,'ts','ts',array['id','fn','ln'],10600);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
values ('lab','Person','{1}','id','{id,creationDate,firstName,lastName}','{id,ts,fn,ln}');
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
select 'lab',n,k,'Person','Person','creationDate','ts' from (values('KNOWS',1),('TYPE2',2),('LIKES',3))t(n,k)""")
out=dict(samples={},plans={},space=[],control={})
sql="select * from pgadj.cypher('lab',%s,%s::jsonb) as t(n bigint)"
def cy(query,params=None,cur=c):
    return run(sql,(query,json.dumps(params or {})),cur)
def explain(name,query,params):
    run("begin")
    plan=run("explain (analyze,buffers,wal,timing off,format json) "+sql,(query,json.dumps(params)))[0][0][0]
    run("rollback")
    out['plans'][name]=plan
    return plan['Plan']
def profile(name,query,args,n,check,r=9):
    samples=[]
    for j in range(r):
        params=args(j)
        values=(query,json.dumps(params))
        start=time.perf_counter_ns()
        rows=run(sql,values)
        elapsed=time.perf_counter_ns()-start
        assert rows==[(n,)],(name,rows,n)
        check(j)
        samples.append(elapsed)
    out['samples'][name]=samples
    plan=explain(name,query,args(r))
    print('PASS',name,round(statistics.median(samples[2:])/1e6,3),plan.get('Heap write batches'),flush=True)
    return plan

def eq(actual,expected):
    assert actual==expected,(actual,expected)
def edges(rounds=9):
    for i,count in enumerate([1,1,1,64],1):
        query=("MATCH (a:Person {id:$a})-[r:KNOWS]->(b:Person) WHERE b.id <= $end "
               "SET r.creationDate=$v RETURN count(*)")
        def check(j):
            eq(run('select count(*) from e where src=%s and ts=%s',(i,1000+j)),[(count,)])
        p=profile('EU'+str(i+2),query,lambda j:dict(a=i,end=20+count,v=1000+j),count,check,rounds)
        if version=='J' and i>=3: assert p['Dense local edits']==count,p
        if version=='J' and i==4: assert p['Locked write targets']==64
    query="""MATCH (a:Person {id:5})-[r:LIKES]->(b:Person {id:21})
             SET r.memo=$s RETURN count(*)"""
    profile("EU1",query,lambda j:dict(s="sample"+str(j)),1,
            lambda j:eq(run("select pgadj_props->>'memo' from e where eid=70001"),[("sample"+str(j),)]),rounds)

def bulk():
    for n in [1000,10000]:
        for vector in [False,True]:
            key=('V' if vector else 'B')+str(n)
            query="UNWIND $ids AS k MATCH (p:Person {id:k}) SET p.creationDate="+("k+$v" if vector else "$v")+" RETURN count(*)"
            def check(j):
                eq(run("select count(*) from v where vid<=%s and ts=%s+%s*vid and (vid%%127<>0 or ctid=pgadj.vertex_tid('lab',vid))",
                       (n,100000+j,int(vector))),[(n,)])
            p=profile(key,query,lambda j:dict(ids=list(range(1,n+1)),v=100000+j),n,check,7)
            if version=='J':
                assert p['Heap write batches']==1 and p['Vector assignments']==n*vector
            run('vacuum (analyze,index_cleanup on) v')

def incidence(cur=c):
    runlist=run("select eid,visible_tid from pgadj.expand('lab',5,'OUT') order by eid",cur=cur)
    eq(runlist,run("select eid,ctid from e where src=5 order by eid",cur=cur))
    return runlist

def multi():
    # Two independently branched Dense groups with one sparse XD group.
    reader=psycopg2.connect('')
    z=reader.cursor()
    z.execute('begin isolation level repeatable read')
    before=incidence(z)
    assert len(before)==5008
    dense="""MATCH (a:Person {id:5})-[r:KNOWS|TYPE2]->(b:Person)
             WHERE b.id IN [21,25,1500,1950] """
    sparse="""MATCH (a:Person {id:5})-[r:LIKES]->(b:Person)
              WHERE b.id IN [21,22,23,24] """
    for name,prefix,n in [('dense',dense,8),('sparse',sparse,4)]:
        query=prefix+"SET r.creationDate=b.id+90000 RETURN count(*)"
        plan=explain(name,query,{})
        eq(incidence(),before)
        if version=='J':
            assert plan[name.capitalize()+' local edits']==n,plan
            assert plan['Vector assignments']==n and plan['Heap write batches']==1
        eq(cy(query),[(n,)])
        eq(run("select count(*) from e where src=5 and ts=90000+dst"),[(8 if name=='dense' else 12,)])
        after=incidence()
        assert sum(x!=y for x,y in zip(after,before))==n
        before=after
    eq(len(incidence(z)),5008)
    assert run('select count(*) from e where src=5 and ts>=90000',cur=z)==[(0,)]
    for name,prefix,n in [('dense',dense,8),('sparse',sparse,4)]:
        query=prefix+"DELETE r RETURN count(*)"
        plan=explain('delete-'+name,query,{})
        if version=='J':assert plan[name.capitalize()+' local edits']==n,plan
        eq(cy(query),[(n,)])
    eq(len(incidence()),4996)
    eq(len(incidence(z)),5008)
    reader.rollback()
    reader.close()
    print('PASS J3 mixed Dense groups, XD, multi-leaf, rollback and old snapshot')

def locks():
    if version!='J':return
    other=psycopg2.connect('')
    other.autocommit=True
    z=other.cursor()
    z.execute("load 'pgadj';set lock_timeout='1s'")
    query="UNWIND $ids AS k MATCH (p:Person {id:k}) SET p.creationDate=k+101 RETURN count(*)"
    try:
        for count in (33,64,512,513):
            a=dict(ids=list(range(1,count+1)))
            p=explain('locks'+str(count),query,a)
            assert p['Locked write targets']==(count if count<=512 else 0)
            if count<=512:
                state=run('select array_agg(ts order by vid) from v where vid<=%s',(count,))
                run("begin")
                eq(cy(query,a),[(count,)])
                eq(cy(query,dict(ids=list(range(2000,2000+count))),z),[(count,)])
                run("rollback")
                eq(run('select array_agg(ts order by vid) from v where vid<=%s',(count,)),state)
    finally:
        other.close()
    print('PASS J4 disjoint concurrent 33/64/512-row writers, 513-row gate and rollback')

def sizes():
    return list(run("""select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense),
                      pg_relation_size(vi),pg_relation_size(v),pg_indexes_size(v),
                      pg_relation_size(e),pg_indexes_size(e),
                      pg_total_relation_size('pgadj.slot_history'),
                      pg_total_relation_size('pgadj.retired_aux')+pg_total_relation_size('pgadj.retired_leaf')
                      from pgadj.registry where name='lab'""")[0])

def cycles():
    # Keep an old snapshot alive during VACUUM. Once released, repeated
    # cycles must reuse history pages instead of growing without bound.
    ids=list(range(501,757))
    q="UNWIND $ids AS k MATCH (p:Person {id:k}) SET p.creationDate=k+$v RETURN count(*)"
    r="MATCH (a:Person {id:5})-[r:KNOWS]->(b:Person {id:300}) SET r.creationDate=$v RETURN count(*)"
    def vacuum():
        start=time.perf_counter_ns()
        for t in ['v','e','pgadj.slot_history','pgadj.retired_leaf','pgadj.retired_aux']:
            run('vacuum (analyze,index_cleanup on) '+t)
        return time.perf_counter_ns()-start
    def verify(cur=c):
        eq(run("""select count(*) from v where vid between 501 and 756
             and ctid=pgadj.vertex_tid('lab',vid)""",cur=cur),[(256,)])
        return run("select sum(ts) from v where vid between 501 and 756",cur=cur)[0][0]
    vacuum()
    other=psycopg2.connect('')
    z=other.cursor()
    z.execute("begin isolation level repeatable read")
    old=verify(z)
    out['initial']=sizes()
    for j in range(16):
        for k in range(8):
            value=300000+8*j+k
            eq(cy(q,dict(ids=ids,v=value)),[(256,)])
            eq(cy(r,dict(v=value)),[(1,)])
        before=sizes()
        elapsed=vacuum()
        if j==0:
            eq(verify(z),old)
            other.rollback()
            other.close()
        eq(verify(),sum(ids)+256*value)
        eq(run("select ts from e where src=5 and dst=300 and type_id=1"),[(value,)])
        incidence()
        out['space'].append([before,sizes(),elapsed])
    for pos in [0,1,2,3]:
        steady=[row[1][pos] for row in out['space'][5:]]
        assert max(steady)-min(steady)<=8192,(pos,steady)
    print('PASS J5 32768 vertex updates, 128 Dense edits, 16 VACUUM cycles and old-snapshot retention')

def control():
    # Matched data and SQL, separate heaps. Differential cost includes
    # changed plans and HOT eligibility. It is not an additive timer.
    for table in ['plain_copy','indexed_copy']:
        run("create table "+table+" as select vid,ts from v order by vid")
        if table=='indexed_copy':
            run("create unique index on indexed_copy(vid);create index on indexed_copy(ts)")
        run('vacuum(freeze,analyze) '+table)
        samples=[]
        for j in range(9):
            p=run("explain(analyze,wal,buffers,timing off,format json) update "+table+
                  " set ts=%s where vid between 1 and 10000",(700000+j,))[0][0][0]
            eq(run("select count(*) from "+table+" where ts=%s",(700000+j,)),[(10000,)])
            samples.append([p['Execution Time'],p['Plan']['WAL Bytes']])
            run('vacuum(index_cleanup on) '+table)
        out['control'][table]=samples
    print('PASS J6 separate logged heap and ordinary B-tree controls')

def edge_replay():
    edges(31)
    other=psycopg2.connect('')
    other.autocommit=True
    z=other.cursor()
    z.execute("load 'pgadj';set lock_timeout='250ms'")
    query="UNWIND $ids AS k MATCH (p:Person {id:k}) SET p.creationDate=k+100 RETURN count(*)"
    run("begin")
    try:
        eq(cy(query,dict(ids=list(range(1,65)))),[(64,)])
        start=time.perf_counter_ns()
        try:
            eq(cy(query,dict(ids=list(range(101,165))),z),[(64,)])
            status='committed'
        except psycopg2.errors.LockNotAvailable:
            status='timeout'
        out['conflict']=[status,time.perf_counter_ns()-start]
        assert status==('timeout' if version=='I' else 'committed')
    finally:
        run('rollback')
        other.close()
    eq(run('select count(*) from v where vid<=64 and ts=vid'),[(64,)])
    eq(run('select count(*) from v where vid between 101 and 164 and ts=vid+100'),
       [(0 if version=='I' else 64,)])
    print('PASS J7 held 64-row writer, disjoint transaction',status)

if os.environ.get('PGADJ_EDGE_REPLAY')=='1':
    edge_replay()
    Path(sys.argv[2]).write_text(json.dumps(out))
    db.close()
    sys.exit(0)
edges()
multi()
bulk()
cycles()
control()
locks()
Path(sys.argv[2]).write_text(json.dumps(out))
