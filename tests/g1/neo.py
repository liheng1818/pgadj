from measure import *
import neo4j
from neo4j import GraphDatabase,READ_ACCESS
import logging
logging.getLogger("neo4j").setLevel(logging.ERROR)
db=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None,connection_timeout=2,notifications_min_severity='OFF')
for r in range(90):
    try:db.verify_connectivity();break
    except Exception:
        time.sleep(1)
else:raise RuntimeError("connect")
s=db.session(database='neo4j',default_access_mode=READ_ACCESS)
def scalar(q,params={}):return s.run(q,params).single(strict=True)[0]
meta=dict(driver=neo4j.__version__,version=s.run('call dbms.components() yield versions,edition return versions,edition').values(),store=scalar('show database neo4j yield store return store'))
print(meta,flush=True);assert meta['store'].startswith('block-')
meta['server']=s.run("SHOW SETTINGS YIELD name,value WHERE name IN ['server.memory.pagecache.size','server.memory.heap.max_size','server.memory.heap.initial_size'] RETURN name,value").values()
meta['counts']=[scalar("MATCH (n) RETURN count(n)"),scalar('MATCH ()-[e]->() RETURN count(e)')]
assert meta['counts']==[graph['nodes'],graph['edges']]
allnodes=s.run('MATCH (n) RETURN toInteger(n.vid),bench.raw(n),elementId(n)').values()
key={v:raw for v,raw,el in allnodes};elid={v:el for v,raw,el in allnodes};back={k:v for v,k in key.items()}
assert len(back)==len(elid)==graph['nodes'] and min(back)>=0
print('internal ID range',min(back),max(back))
meta['ids']=[min(back),max(back)]
meta['values']=s.run("MATCH (n:Person) RETURN count(n),sum(n.creationDate),sum(size(n.firstName))").single().values()+s.run("MATCH ()-[r:KNOWS]->() RETURN count(r),sum(r.creationDate)").single().values()
assert meta['values'][0]==9892 and meta['values'][3]==180623
print(meta)
q='CALL bench.props($root,$maximum,$hops,$outgoing,$arm,$check) YIELD ns,reached,expanded,examined,faults,vcount,ecount,vsum,esum,ids,ends RETURN ns,reached,expanded,examined,faults AS reads,vcount,ecount,vsum,esum,ids,ends'
meta['query']=q
params=[dict(root=key[x['vid']],maximum=max(back),hops=x['depth'],outgoing=x['dir']=='OUT') for x in work]
def sample(i,a,check=False):
    t=time.perf_counter_ns()
    r=s.run(q,params[i],arm=a,check=check).single(strict=True).data()
    r['e2e']=time.perf_counter_ns()-t
    ids=r.pop('ids');ends=r.pop('ends')
    if check:
        pairs=[];prev=1
        for d,j in enumerate(ends,1):
            if not j:break
            pairs.extend((back[n],d) for n in ids[prev-1:j-1]);prev=j
        assert digest(sorted(pairs))==work[i]['answer']
    return r
meta['checks']=[]
for i in range(len(work)):
    for a in arms:
        r=sample(i,a,a=='VE')
        verify(i,a,r,'neo')
    meta['checks'].append(work[i]['answer'])
print('PASS 25 ID-distance sets, 125 cursor results')
run('neo',sample,meta)
s.close();db.close()
