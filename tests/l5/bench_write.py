"""Interactive v2 write templates against SF1 plus a connected, deterministic test thread."""
from pathlib import Path
import sys,json,time,hashlib,os
assert __debug__
eng=sys.argv[1]
unified=eng=='pg09'
pg=eng in ('pg','pg09')
sf1=sys.argv[3:]==['sf1']
if unified:
    assert sf1 or sys.argv[2:]==['1','fixture']
if sf1:
    assert eng in ('pg','pg09','neo') and int(sys.argv[2])==10
P,F,M,C,R=[900000000000000+i for i in range(5)]
A=933
T=1600000000000
labels={P:1,F:4,M:2,C:3,R:3,A:1}
rel='- KNOWS HAS_CREATOR REPLY_OF IS_LOCATED_IN CONTAINER_OF HAS_MODERATOR HAS_MEMBER LIKES HAS_TAG HAS_INTEREST STUDY_AT WORK_AT'.split()
# The three zero IDs refer to disjoint labels (Country, Company, Tag).
def params(x):
    return dict(personId=P,personFirstName='Alice',personLastName='L3',gender='female',
        birthday=631152000000,creationDate=T,locationIP='192.0.2.1',browserUsed='Example',
        languages=['en','es'],emails=['a@example.org'],cityId=111,tagIds=[0,1],studyAt=[[1575,2011]],
        workAt=[[0,2012]],forumId=F,forumTitle='Album L3',moderatorPersonId=P,postId=M,
        authorPersonId=A if x=='U7r' else P,commentId=R if x=='U7r' else C,
        countryId=0,language='en',content='test',imageFile='',length=4,
        replyToPostId=0 if x=='U7r' else M,replyToCommentId=C if x=='U7r' else 0,
        person1Id=P,person2Id=A)
def spec(x):
    u=params(x)
    z=u['commentId']
    if x=='U1':return P,[(P,4,111),(P,10,0),(P,10,1),(P,11,1575),(P,12,0)]
    if x=='U4':return F,[(F,6,P),(F,9,0),(F,9,1)]
    if x=='U6':return M,[(M,2,P),(F,5,M),(M,4,0),(M,9,0),(M,9,1)]
    if x.startswith('U7'):return z,[(z,2,u['authorPersonId']),(z,3,C if z==R else M),(z,4,0),(z,9,0),(z,9,1)]
    return None,[{'2':(P,8,M),'3':(P,8,C),'5':(F,7,P),'8':(P,1,A)}[x[1]]]
def prop(k):
    return {1:T,7:T,8:T,11:2011,12:2012}.get(k)
if pg:
    import psycopg2
    db=psycopg2.connect('')
    db.autocommit=True
    c=db.cursor()
    c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct'")
    def heap_counts():
        if sf1:
            # Single-client run. Flush this backend's just-committed counters.
            # Avoid a pair of full scans between consecutive operations.
            c.execute("select pg_stat_force_next_flush()")
            c.execute("""select n_tup_ins - n_tup_del from pg_stat_user_tables
                      where relid in ('vertex'::regclass,'e'::regclass) order by relname desc""")
            v,e=c.fetchall()
            return v[0],e[0]
        c.execute("select (select count(*) from vertex),(select count(*) from e)")
        return c.fetchone()
    def check():
        c.execute("select vid,id,ts from vertex where id=any(%s)",([P,F,M,C,R],))
        vs=c.fetchall()
        assert sorted(j for _,j,_ in vs)==sorted(nodes)
        got=[]
        for v,j,ts in vs:
            assert ts==T
            c.execute("""select b.id,e.type_id,e.ts,e.dst,e.eid from pgadj.expand('sfadj',%s,'OUT') x
              join e on e.eid=x.eid join vertex b on b.vid=x.neighbor
              where e.src=%s and e.dst=x.neighbor""",(v,v))
            for dst,k,y,w,i in c.fetchall():
                assert y==prop(k)
                got.append((j,k,dst))
                c.execute("select count(*) from pgadj.expand_into('sfadj',%s,%s,'IN',%s) where eid=%s",(w,v,k,i))
                assert c.fetchone()[0]==1
        return got
else:
    from neo4j import GraphDatabase
    db=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None)
    s=db.session(database='neo4j')
    def check():
        got=[]
        actual=[]
        for i,l in [(P,'Person'),(M,'Post'),(C,'Comment'),(R,'Comment'),(F,'Forum')]:
            rec=s.run('MATCH (n:'+l+' {id:$i}) OPTIONAL MATCH (n)-[e]->(m) RETURN n.creationDate,type(e),m.id,coalesce(e.classYear,e.workFrom,e.creationDate)',i=i).values()
            if rec:actual.append(i)
            for t,r,v,y in rec:
                assert t==T
                if r:
                    k=rel.index(r)
                    assert y==prop(k)
                    got.append((i,k,v))
        assert sorted(actual)==sorted(nodes)
        return got
# Optional separate instrumented replay. Never mix it into timed samples.
diagnostic=os.environ.get('PGADJ_U4_DIAG','')
profiles=[]
cascade=os.environ.get('PGADJ_CASCADE_DIAG','')
if cascade:
    assert sf1 and unified and not diagnostic and cascade in ('I','J')
if diagnostic:
    assert sf1 and unified and diagnostic in ('I1','H1','H2','I2')
steps='U1 U4 U5 U6 U7 U7r U2 U3 U8 D2 D3 D5 D8 D7 U7 U7r D6 U6 U7 U7r D4 U4 U6 U7 U7r D1'.split()
nodes=set()
edges=set()
result=[]
assert not check()
for cycle in range(int(sys.argv[2])):
  for x in steps:
    template='interactive-'+('update' if x[0]=='U' else 'delete')+'-'+x[1]+'.cypher'
    q=Path('../l3/queries',template).read_text()
    args=params(x)
    before=len(nodes),len(edges)
    if x.startswith('U'):
        i,es=spec(x)
        if i:nodes.add(i)
        edges.update(es)
    elif x in ('D2','D3','D5','D8'):
        edges.remove(spec(x)[1][0])
    else:
        gone={'D7':{C,R},'D6':{M,C,R},'D4':{F,M,C,R},'D1':{P,F,M,C,R}}[x]
        nodes-=gone
        edges={e for e in edges if not gone.intersection((e[0],e[2]))}
    expect=(abs(len(nodes)-before[0]),abs(len(edges)-before[1]))
    if pg and (sf1 or unified):
        initial=heap_counts()
    if cascade and x=='D1':
        # The measured autocommit command still checks the count and both
        # heap deltas. Never merge this entire replay into the formal run.
        c.execute("BEGIN")
        c.execute("EXPLAIN (ANALYZE,BUFFERS,WAL,TIMING OFF,FORMAT JSON) "
                  "SELECT * FROM pgadj.cypher('sfadj',%s,%s::jsonb) AS t(n bigint)",(q,json.dumps(args)))
        p=c.fetchone()[0][0]
        c.execute("ROLLBACK")
        plan=p["Plan"]
        assert [plan[k] for k in ("Delete vertex inputs","Unique detach expands","Unique edge deletes")]==[60,5,23]
        profiles.append(p)
        # PostgreSQL tracks attempted deletes even on abort.
        initial=heap_counts()
    t=time.perf_counter_ns()
    if diagnostic and x=='U4':
        c.execute("BEGIN")
        args_sql=(q,json.dumps(args))
        start=time.perf_counter_ns()
        c.execute("explain (analyze,buffers,wal,timing off,format json) "
                  "select * from pgadj.cypher('sfadj',%s,%s::jsonb) as t(n bigint)",args_sql)
        plan=c.fetchone()[0][0]
        done=time.perf_counter_ns()
        c.execute("COMMIT")
        end=time.perf_counter_ns()
        assert plan['Plan']['Actual Rows']==0
        profiles.append([cycle,1+len(profiles)%2,done-start,end-done,plan])
        counts=value=None
    elif unified:
        c.execute("select * from pgadj.cypher('sfadj',%s,%s::jsonb) as t(n bigint)",(q,json.dumps(args)))
        rows=c.fetchall()
        assert len(rows)==int(x.startswith('D')), (x,rows)
        value=rows[0][0] if rows else None
        counts=None
    elif pg:
        if sys.argv[-1]=='plan' and x=='D1':
            c.execute("begin")
            c.execute("explain (analyze,format json,buffers,wal) select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)",(q,json.dumps(args)))
            plan=c.fetchone()[0][0]['Plan']
            c.execute("rollback")
            Path('results/d1-plan.json').write_text(json.dumps(plan,indent=2))
            assert plan['Unique detach expands']==5 and plan['Unique edge deletes']==23 and plan['Delete vertex inputs']==60,plan
        c.execute("select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)",(q,json.dumps(args)))
        a,b,h,d,sets,ret=c.fetchone()
        assert sets==0 and c.rowcount==1
        counts=a+h,b+d
        value=ret[0][0] if ret else None
    else:
        stream=s.run(q,args)
        data=stream.values()
        value=data[0][0] if data else None
        z=stream.consume().counters
        counts=(z.nodes_created+z.nodes_deleted,z.relationships_created+z.relationships_deleted)
    elapsed=time.perf_counter_ns()-t
    if pg and (sf1 or unified):
        delta=tuple((new-old)*(1 if x.startswith('U') else -1) for old,new in zip(initial,heap_counts()))
        assert delta==expect,(x,delta,expect)
        if unified:counts=delta
    assert counts==expect,(x,counts,expect)
    assert sorted(check())==sorted(edges),x
    result.append([x,*counts,elapsed,hashlib.sha256(q.encode()).hexdigest(),value,cycle])
    print('PASS',cycle,x,counts,value,flush=True)
assert not nodes and not edges
if not pg:s.close()
db.close()
if sf1:
    assert len(result)==260 and len({x[4] for x in result})==16
    dest='results/'+dict(pg='l5',pg09='pg09',neo='block')[eng]+'-writes.json'
else:
    dest='build/'+eng+'-fixture.json' if len(sys.argv)>3 else 'results/'+eng+'-ldbc.json'
if cascade:
    assert len(profiles)==10
    Path("results/d1-"+cascade+".json").write_text(json.dumps(dict(rows=result,profiles=profiles)))
elif diagnostic:
    assert len(profiles)==20
    Path('results/u4-'+diagnostic+'.json').write_text(json.dumps(dict(rows=result,profiles=profiles)))
else:
    if os.environ.get("PGADJ_WRITE_RECHECK"):
        label=os.environ["PGADJ_WRITE_RECHECK"]
        assert unified and sf1 and label in ("G1","H1","I1","I2","H2","G2")
        dest=f"results/autocommit-{label}.json"
    Path(dest).write_text(json.dumps(result,indent=1))
