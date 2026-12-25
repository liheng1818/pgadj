"""Single row, autocommit, includes PG staging and driver round trips."""
import sys,time,json
from pathlib import Path
assert __debug__
eng=sys.argv[1]
pg=eng=='pg'
if pg:
    from load_core import connect
    db,c=connect()
    c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';create temp table iv(like vertex);create temp table ie(like e)")
    def run(q,args):
        c.execute(q,args)
        return c.fetchone()[0]
else:
    from neo4j import GraphDatabase
    db=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None)
    s=db.session(database='neo4j')
    s.run('CREATE INDEX fixture IF NOT EXISTS FOR (n:Mutation) ON (n.vid)').consume()
    s.run('call db.awaitIndexes(120)').consume()
samples=[]
for i in range(42):
    v=3209800+i
    eid=18900000+i
    for op in (['VI','EI'] if i else ['VI']):
        if op=='VI':
            sql="delete from iv;insert into iv(vid,id,label_id,ts) values(%s,%s,42,1);select pgadj.mutate('sfadj','vinsert',null,null,null,'iv')"
            args=(v,v)
            cy="CREATE (:Mutation {vid:$v,id:$v,ts:1})"
        else:
            sql="delete from ie;insert into ie(src,dst,eid,type_id,ts) values(%s,%s,%s,1,42);select pgadj.mutate('sfadj','einsert',null,null,null,'ie')"
            args=(v-1,v,eid)
            cy="MATCH (a:Mutation {vid:$u}),(b:Mutation {vid:$v}) CREATE (a)-[:KNOWS {eid:$eid,creationDate:42}]->(b)"
        t=time.perf_counter_ns()
        if pg:res=run(sql,args)
        else:res=s.run(cy,u=v-1,v=v,eid=eid).consume().counters
        elapsed=time.perf_counter_ns()-t
        assert (res['changed'] if pg else res.nodes_created+res.relationships_created)==1
        if i:samples.append((op,i,elapsed))
    if i:
        if pg:
            for src,dst,d in [(v-1,v,'OUT'),(v,v-1,'IN')]:
                assert run("select count(*) from pgadj.expand('sfadj',%s,%s,1) where neighbor=%s and eid=%s",(src,d,dst,eid))==1
        else:
            assert s.run("MATCH (:Mutation {vid:$u})-[e:KNOWS {eid:$eid}]->(:Mutation {vid:$v}) RETURN count(e)",u=v-1,v=v,eid=eid).single()[0]==1
if not pg:s.close()
db.close()
Path('results/'+eng+'-insert.json').write_text(json.dumps(samples))
print('PASS inserts',eng,len(samples))
