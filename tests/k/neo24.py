from cases import *
import time,statistics
from neo4j import GraphDatabase
assert __debug__
db=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None)
s=db.session(database='neo4j')
def call(q,**args):
    return s.run(q,**args).values()
def scalar(q,**args):
    a=call(q,**args)
    assert len(a)==1,(q,len(a))
    return a[0][0]
engine=scalar('SHOW DATABASE neo4j YIELD store RETURN store')
assert engine.startswith('block')
assert scalar("MATCH (n) RETURN count(n)")==3181724
assert scalar("MATCH ()-[r]->() RETURN count(r)")==17256038
cases=build()
vs,es=fixture(cases)
call('CREATE INDEX fixture IF NOT EXISTS FOR (n:Mutation) ON (n.vid)')
call('CALL db.awaitIndexes(120)')
vmap={};emap={}
for i in range(0,len(vs),2048):
    vmap.update(call("UNWIND $rows AS x CREATE (n:Mutation {vid:x}) RETURN x,elementId(n)",rows=vs[i:i+2048]))
for i in range(0,len(es),2048):
    emap.update(call("UNWIND $rows AS x MATCH (a:Mutation {vid:x[0]}),(b:Mutation {vid:x[1]}) CREATE (a)-[r:KNOWS {creationDate:42}]->(b) RETURN x[2],elementId(r)",rows=es[i:i+2048]))
assert len(vmap)==len(vs) and len(emap)==len(es)
for x in cases:
    if x['key'].startswith('VU'):
        vmap[x['vid']]=scalar("MATCH (v:"+x['label']+" {id:$id}) RETURN elementId(v)",id=x['id'])
    if 'src' in x:
        emap[x['eid']]=scalar("MATCH (a:Person {id:$src})-[r:"+x['rel']+"]->(b:"+x['label']+" {id:$dst}) RETURN elementId(r)",src=x['src'],dst=x['dst'])
samples=[]
for x in cases:
    k=x['key']
    args={}
    if k.startswith(('VU','VD')):
        select="MATCH (v) WHERE elementId(v)=$id "
        args['id']=vmap[x['vid']]
        if k.startswith('VU'):
            args['val']=x['value']
            command=select+"SET v."+x['neo']+"=$val RETURN count(v)"
            verify=select+"RETURN v."+x['neo']
        else:
            command=select+"WITH v,1 AS n "+("DELETE" if k=='VD1' else "DETACH DELETE")+" v RETURN count(n)"
            verify=select+"RETURN count(v)"
    else:
        ids=[emap[i] for i in range(x['eid'],x['eid']+x['count'])]
        args['ids']=ids
        select="MATCH ()-[r]->() WHERE elementId(r) IN $ids "
        if k.startswith('EU'):
            args['val']=x['value']
            command=select+"SET r."+x['neo']+"=$val RETURN count(r)"
            verify=select+"AND r."+x['neo']+"=$val RETURN count(r)"
        else:
            command=select+"WITH r,1 AS n DELETE r RETURN count(n)"
            verify=select+"RETURN count(r)"
    if x['round']==0:
        plan=s.run("EXPLAIN "+command,**args).consume().plan
        assert 'ByElementIdSeek' in str(plan),str(plan)[:500]
    t=time.perf_counter_ns()
    n=scalar(command,**args)
    elapsed=time.perf_counter_ns()-t
    assert n==x['count'],(k,n)
    got=scalar(verify,**args)
    expected=x['value'] if k.startswith('VU') else n if k.startswith('EU') else 0
    assert got==expected,(k,got)
    if k.startswith('ED'):
        assert scalar("MATCH (n) WHERE elementId(n)=$id RETURN COUNT { (n)-->() }",id=vmap[x['vid']])==x['degree']-n
    if k.startswith('VD') and x['degree']:
        assert scalar("MATCH ()-[r]->() WHERE elementId(r) IN $ids RETURN count(r)",ids=[emap[j] for j in range(x['eid'],x['eid']+x['degree'])])==0
    samples.append([k,x['round'],elapsed,n])
    if len(samples)%24==0:print('verified',len(samples),flush=True)
Path('results/neo24.json').write_text(json.dumps(dict(engine=engine,sha=key(cases),warm=WARM,samples=samples)))
print('PASS 24 workloads',len(samples),key(cases))
s.close()
db.close()
