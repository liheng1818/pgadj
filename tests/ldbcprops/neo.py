from common import *
import neo4j,logging,re
logging.getLogger("neo4j").setLevel(logging.ERROR)
db=neo4j.GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None,connection_timeout=2,notifications_min_severity='OFF')
for r in range(90):
    try:db.verify_connectivity();break
    except Exception:time.sleep(1)
else:raise RuntimeError("connect")
s=db.session(database='neo4j',default_access_mode=neo4j.READ_ACCESS)
def scalar(q):return s.run(q).single(strict=True)[0]
meta=dict(driver=neo4j.__version__,version=s.run('call dbms.components() yield versions,edition return versions,edition').values(),store=scalar('show database neo4j yield store return store'))
assert meta['store']=='block-block-1.1'
meta['server']=s.run("SHOW SETTINGS YIELD name,value WHERE name IN ['server.memory.pagecache.size','server.memory.heap.max_size','server.memory.heap.initial_size'] RETURN name,value").values()
meta['counts']=[scalar("MATCH (n) RETURN count(n)"),scalar('MATCH ()-[e]->() RETURN count(e)')]
assert meta['counts']==[graph['nodes'],graph['edges']]
with db.session(database='neo4j') as w:
    for label,prop in [('Person','id'),('Person','firstName'),('Country','name')]:
        w.run(f'CREATE INDEX IF NOT EXISTS FOR (p:{label}) ON (p.{prop})').consume()
    w.run("CALL db.awaitIndexes(120)").consume()
meta['indexes']=s.run('SHOW INDEXES YIELD type,labelsOrTypes,properties,state RETURN *').values()
print(meta)
q={}
for a in ['IS1','IS3','IC1','IC11']:
    suffix=('short' if a.startswith('IS') else 'complex')+'-'+a[2:]
    t=Path('ref/interactive-'+suffix+'.cypher').read_text()
    t=re.sub(r'CASE (uni[.]name|company[.]name)\s+WHEN null',r'CASE WHEN \1 IS NULL',t)
    q[a]=t
for a in ['T','V','E','VE']:
    v='sum(size(f.firstName)+size(f.lastName))' if 'V' in a else '0'
    e='sum(r.creationDate)' if 'E' in a else '0'
    q[a]='MATCH (p:Person {id:$personId})-[r:KNOWS]-(f:Person) RETURN count(*),'+v+' AS names,'+e+' AS ts'
for a,v in [('B','0'),('BH','sum(f.creationDate)'),('BN','sum(size(f.firstName)+size(f.lastName))')]:
    q[a]='MATCH (p:Person {id:$personId})-[:KNOWS*1..2]-(f:Person) WHERE f<>p WITH DISTINCT f RETURN count(*),'+v+' AS v'
for a,v in [('W','0'),('WE','sum(w.workFrom)')]:
    q[a]='MATCH (c:Country {name:$countryName})<-[:IS_LOCATED_IN]-(o:Company)<-[w:WORK_AT]-(f:Person) RETURN count(*),'+v+' AS y'
q={a:'CYPHER 5\n'+v for a,v in q.items()}
meta['queries']=q
def query(a,args):return s.run(q[a],args).values()
if os.environ.get('PROFILE_ONLY')=='1':
    old=load('results/neo.json')['meta']
    for k in ['counts','queries','version','store','server']:assert old[k]==meta[k]
    for _ in range(3):
        for a,ls in cases.items():
            for i,c in enumerate(ls):validate(a,i,query(a,c['args']))
else:run('neo',meta,query)
plans={}
def clean(x):
    return {k:x[k] for k in ('operatorType','rows','dbHits','pageCacheHits','pageCacheMisses','time','args') if k in x}|{'children':[clean(c) for c in x.get('children',[])]}
for a,ls in cases.items():
    plans[a]=[]
    for i,c in enumerate(ls):
        cur=s.run('PROFILE '+q[a],c['args'])
        validate(a,i,cur.values())
        plans[a].append(clean(cur.consume().profile))
    print(a,'profiled')
save('results/neo-plans.json',plans)
s.close();db.close()
