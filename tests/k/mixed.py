"""Same disjoint workers, ratios and commit boundaries on both databases."""
import sys,json,statistics,time,random,threading,os
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
assert __debug__
eng=sys.argv[1]
pg=eng=='pg'
base=3210000
edge_base=18000000
profiles={'R100':(100,0,0),'R95':(95,3,1),'R80':(80,10,5),'R50':(50,20,15),'W100':(0,50,25)}
workers=[1,2,4,8,16]
clock=time.perf_counter_ns
if pg:
    import psycopg2
    def connect():
        db=psycopg2.connect('')
        db.autocommit=True
        c=db.cursor()
        c.execute("load 'pgadj';set statement_timeout='90s';set pgadj.enable_vm=on;set pgadj.dense_layout='direct'")
        return db,c
    db,c=connect()
    c.execute("""create temp table hubs(like vertex);insert into hubs(vid,id,label_id,ts)
     select i,i,42,1 from generate_series(%s,%s) i""",(base,base+10199))
    c.execute("select pgadj.mutate('sfadj','vinsert',null,null,null,'hubs')")
    c.execute("""create temp table init_edges(like e);insert into init_edges(eid,src,dst,type_id,ts)
     select %s+i*10+j,%s+i*10,%s+i*10+j,1,42
     from generate_series(0,15)i,generate_series(1,5)j""",(edge_base,base,base))
    c.execute("select pgadj.mutate('sfadj','einsert',null,null,null,'init_edges')")
else:
    from neo4j import GraphDatabase
    driver=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None)
    db=driver.session(database='neo4j')
    db.run("UNWIND range($start,$last) AS i CREATE (:Mutation {vid:i,creationDate:1})",start=base,last=base+10199).consume()
    db.run("""UNWIND range(0,15) AS i UNWIND range(1,5) AS j
       MATCH (a:Mutation {vid:$b+i*10}),(b:Mutation {vid:$b+i*10+j})
       CREATE (a)-[:KNOWS {creationDate:42}]->(b)""",b=base).consume()
    assert db.run('MATCH (a:Mutation) WHERE a.vid>=$b RETURN count(a)',b=base).single()[0]==10200
results={'engine':eng,'runs':[],'sizes':[]}
def flush():
    Path('results/'+eng+'-mixed.json').write_text(json.dumps(results))
def job(i,barrier,p,idx):
    x=base+i*10;y=x+5;eid=edge_base+i*10+5
    if pg:
        conn,cur=connect()
        cur.execute('create temp table ins(like e);insert into ins(src,dst,eid,type_id,ts) values(%s,%s,%s,1,42)',(x,y,eid))
        def one(op,val):
            if op=='r':
                cur.execute("select count(*) from pgadj.expand('sfadj',%s,'OUT',1)",(x,))
                return cur.fetchone()[0]
            if op=='u':cur.execute("select pgadj.mutate('sfadj','vset',array[%s]::bigint[],'ts',%s)",(x,str(val)))
            if op=='d':cur.execute("select pgadj.mutate('sfadj','edelete',array[%s]::bigint[])",(eid,))
            if op=='i':cur.execute("select pgadj.mutate('sfadj','einsert',null,null,null,'ins')")
            return cur.fetchone()[0]['changed']
    else:
        conn=driver.session(database='neo4j')
        def one(op,val):
            q={'r':'MATCH (p:Mutation {vid:$a})-[:KNOWS]->() RETURN count(*)',
               'u':'MATCH (p:Mutation {vid:$a}) SET p.creationDate=$v RETURN count(*)',
               'd':'MATCH (p:Mutation {vid:$a})-[r:KNOWS]->(q:Mutation {vid:$b}) DELETE r RETURN count(*)',
               'i':'MATCH (p:Mutation {vid:$a}),(q:Mutation {vid:$b}) CREATE (p)-[:KNOWS {creationDate:42}]->(q) RETURN count(*)'}[op]
            return conn.run(q,a=x,b=y,v=val).values()[0][0]
    nr,nu,nd=profiles[p]
    ops=list('r'*nr+'u'*nu+'x'*(2*nd))
    random.Random(idx*1000+i).shuffle(ops)
    assert len(ops)==100
    assert one('r',0)==5
    barrier.wait(timeout=60)
    begin=clock()
    present=True
    samples=[]
    for z,op in enumerate(ops):
        if op=='x':op='d' if present else 'i'
        t=clock()
        count=one(op,idx*1000+z+100)
        samples.append((op,clock()-t))
        assert count==(4+int(present) if op=='r' else 1),(op,count,x)
        if op in 'di':present=not present
    end=clock()
    assert present and one('r',0)==5
    conn.close()
    return begin,end,samples
for n in workers:
    for p in profiles:
        gate=threading.Barrier(n)
        with ThreadPoolExecutor(max_workers=n) as pool:
            runs=list(pool.map(lambda i:job(i,gate,p,len(results['runs'])),range(n)))
        ns=max(t[1] for t in runs)-min(t[0] for t in runs)
        vals=[x for r in runs for x in r[2]]
        results['runs'].append([n,p,ns,vals])
        print(eng,n,p,round(len(vals)*1e9/ns),flush=True)
        flush()
for n in (1,10,100,1000,10000):
    keys=list(range(base+200,base+200+n))
    values=[]
    for j in range(6):
        val=55000000+n+j
        t=clock()
        if pg:
            c.execute("select pgadj.mutate('sfadj','vset',%s::bigint[],'ts',%s)",(keys,str(val)))
            count=c.fetchone()[0]['changed']
        else:
            count=db.run("UNWIND $keys AS k MATCH (a:Mutation {vid:k}) SET a.creationDate=$v RETURN count(*)",keys=keys,v=val).values()[0][0]
        values.append(clock()-t)
        assert count==n
    if pg:
        c.execute("select count(*) from vertex where vid=any(%s) and ts=%s",(keys,val))
        assert c.fetchone()[0]==n
    else:assert db.run("UNWIND $keys AS k MATCH (a:Mutation {vid:k}) WHERE a.creationDate=$v RETURN count(*)",keys=keys,v=val).single()[0]==n
    results['sizes'].append([n,values])
    print('batch',n,statistics.median(values[1:])/1e6,flush=True)
    flush()
db.close()
if not pg:driver.close()
print('PASS mixed',eng,sum(len(t[3]) for t in results['runs']),len(results['sizes']))
