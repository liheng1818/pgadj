"""Disposable databases only. Matching single-client auto-commit trials."""
import os,sys,time,json,statistics
from pathlib import Path
assert __debug__ and sorted(os.sched_getaffinity(0))==[0,1]
engine=sys.argv[1]
pg=engine=='pg'
assert engine in ('pg','neo')
N=51
degrees=[2,24,160,1025]
rows=[]
runs=[]
end=10000
for j in range(N):
    stars={}
    for d in degrees:
        src=end+1
        stars[d]=src
        for y in range(src+1,src+d+1):rows.append([src,y,y])
        end+=1+d
    runs.append(stars)
high=end+N+1
if pg:
    import psycopg2,io
    db=psycopg2.connect('')
    db.autocommit=True
    c=db.cursor()
    def execute(q,args=()):
        c.execute(q,args)
        if c.description:return c.fetchone()[0]
    assert execute('show data_directory')==os.environ['PGDATA']
    print(execute('show server_version'))
    for k in ('fsync','synchronous_commit','full_page_writes'):assert execute('show '+k)=='on'
    execute("""create extension pgadj;load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';
       create table v(vid bigint primary key,label_id int not null,stamp bigint);
       create table e(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,val bigint)""")
    execute("insert into v select i,13,1 from generate_series(1,%s)i union all select %s,13,1",(end,high))
    c.copy_from(io.StringIO(''.join(f'{eid}\t{x}\t{y}\t23\t1\n' for x,y,eid in rows)),'e')
    for t in ('v','e'):execute('vacuum (analyze,freeze) '+t)
    execute("select pgadj.create_graph_index('test','v','e','C32',23,'val','stamp')")
    execute("create temp table iv(like v);create temp table ie(like e)")
    assert execute("select count(*) from v")==end+1 and execute("select count(*) from e")==len(rows)
else:
    from neo4j import GraphDatabase
    driver=GraphDatabase.driver("bolt://127.0.0.1:17764",auth=None)
    db=driver.session(database='neo4j')
    def execute(q,**p):
        return db.run(q,**p).values()[0][0]
    fmt=execute('show database neo4j yield store return store')
    print(fmt)
    assert fmt=='block-block-1.1' and execute('match (v) return count(*)')==0
    db.run('CREATE CONSTRAINT v_key FOR (n:V) REQUIRE n.vid IS UNIQUE').consume()
    db.run('CREATE CONSTRAINT e_key FOR ()-[r:R]-() REQUIRE r.eid IS UNIQUE').consume()
    db.run('CALL db.awaitIndexes(120)').consume()
    for i in range(1,end+1,4096):
        db.run('UNWIND range($a,$b) AS k CREATE (:V {vid:k,stamp:1})',a=i,b=min(end,i+4095)).consume()
    db.run('CREATE (:V {vid:$id,stamp:1})',id=high).consume()
    for i in range(0,len(rows),2048):
        sl=rows[i:i+2048]
        assert execute("""UNWIND $rows AS x MATCH (a:V {vid:x[0]}),(b:V {vid:x[1]})
            CREATE (a)-[:R {eid:x[2],val:1}]->(b) RETURN count(*)""",rows=sl)==len(sl)
    assert execute("match (n:V) return count(*)")==end+1 and execute("match ()-[r:R]->() return count(*)")==len(rows)
print("loaded",end+1,len(rows),flush=True)
out={'engine':engine,'vertices':end+1,'edges':len(rows),'trials':[]}
def flush():
    Path(f'results/{engine}.json').write_text(json.dumps(out))
def point(op,j,key,cmd,params,cypher,args,expect=1,warm=20):
    t=time.perf_counter_ns()
    if pg:res=execute(cmd,params)
    else:res=execute(cypher,**args)
    ns=time.perf_counter_ns()-t
    count=(res['vertices']['changed'] if op.startswith('DD') else res['changed']) if pg else res
    assert count==expect,(op,count,expect)
    if pg and op.startswith('DD'):assert res['edges']['changed']==int(op[2:])
    out['trials'].append([op,j,j<warm,ns,expect,key])
for j,stars in enumerate(runs):
    v=end+j+1;src=stars[24];eid=v+1000000
    if pg:
        execute("delete from iv; delete from ie")
        execute("insert into iv values(%s,13,1)",(v,))
        execute("insert into ie values(%s,%s,%s,23,1)",(eid,src,v))
    point('VI',j,v,"select pgadj.mutate('test','vinsert',null,null,null,'iv')",(),
          "CREATE (:V {vid:$v,stamp:1}) RETURN count(*)",dict(v=v))
    point('EI',j,v,"select pgadj.mutate('test','einsert',null,null,null,'ie')",(),
          "MATCH (a:V {vid:$a}),(b:V {vid:$b}) CREATE (a)-[:R {eid:$id,val:1}]->(b) RETURN count(*)",dict(a=src,b=v,id=eid))
    point('VU',j,src,"select pgadj.mutate('test','vset',array[%s]::bigint[],'stamp',%s)",(src,str(99+j)),
          "MATCH (a:V {vid:$a}) SET a.stamp=$val RETURN count(*)",dict(a=src,val=99+j))
    point('EU',j,eid,"select pgadj.mutate('test','eset',array[%s]::bigint[],'val',%s)",(eid,str(77+j)),
          "MATCH ()-[r:R {eid:$id}]->() SET r.val=$val RETURN count(*)",dict(id=eid,val=77+j))
    if pg:
        assert execute("select stamp from v where vid=%s",(src,))==99+j
        assert execute("select val from e where eid=%s and src=%s and dst=%s",(eid,src,v))==77+j
        assert execute("select count(*) from pgadj.expand('test',%s,'OUT')",(src,))==25
    else:
        assert execute("MATCH (v:V {vid:$a})-[e:R {eid:$id}]->(w:V {vid:$b}) return [v.stamp,e.val]",a=src,id=eid,b=v)==[99+j,77+j]
    point('ED',j,eid,"select pgadj.mutate('test','edelete',array[%s]::bigint[])",(eid,),
          "MATCH ()-[r:R {eid:$id}]->() DELETE r RETURN count(*)",dict(id=eid))
    point('VD',j,v,"select pgadj.mutate('test','vdelete',array[%s]::bigint[])",(v,),
          "MATCH (a:V {vid:$a}) DELETE a RETURN count(*)",dict(a=v))
    for degree,key in stars.items():
        point('DD'+str(degree),j,key,"select pgadj.detach_delete('test',array[%s]::bigint[])",(key,),
              "MATCH (a:V {vid:$a}) DETACH DELETE a RETURN count(*)",dict(a=key))
    if j%10==0:print('cycle',j,flush=True);flush()
if pg:
    assert execute("select count(*) from v")==end+1-N*len(degrees)
    assert execute("select count(*) from e")==0
else:
    assert execute("match (a:V) return count(*)")==end+1-N*len(degrees)
    assert execute("match ()-[r:R]->() return count(*)")==0
for size in [1,10,100,1000,10000]:
    keys=list(range(1,size+1))
    for j in range(12):
        val=500+size+j
        point('B'+str(size),j,size,"select pgadj.mutate('test','vset',%s::bigint[],'stamp',%s)",(keys,str(val)),
              "UNWIND $keys AS key MATCH (n:V {vid:key}) SET n.stamp=$val RETURN count(*)",dict(keys=keys,val=val),size,3)
    if pg:assert execute("select count(*) from v where vid=any(%s) and stamp=%s",(keys,val))==size
    else:assert execute("UNWIND $keys AS k MATCH (n:V {vid:k}) where n.stamp=$val return count(*)",keys=keys,val=val)==size
    print('batch',size,flush=True);flush()
db.close()
if not pg:driver.close()
out['ok']=True
flush()
print('PASS',engine,len(out['trials']))
