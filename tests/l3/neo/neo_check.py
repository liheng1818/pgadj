from neo4j import GraphDatabase
import time,json,subprocess,collections
from model import V,E
from pathlib import Path
uri='bolt://127.0.0.1:7764'
if __name__=='__main__':
 g=GraphDatabase.driver(uri,auth=None,connection_timeout=2)
 for i in range(90):
  try:g.verify_connectivity();break
  except Exception:time.sleep(1)
 with g.session(database='neo4j') as s:
  def scalar(q):return s.run(q).single(strict=True)[0]
  print(s.run('call dbms.components() yield versions,edition return versions,edition').values())
  store=s.run('show database neo4j yield * return name,store').values()
  print(store)
  assert store[0][1].startswith('block-')
  m=json.load(open('manifest.json'))
  for name in V:
   n=scalar('MATCH (v:'+name+') RETURN count(v)')
   assert n==m[name]['rows']
   print(name,n)
  assert scalar('MATCH (v) RETURN count(v)')==3181724
  assert scalar('MATCH ()-[e]->() RETURN count(e)')==17256038
  for name in list(V)+['Message']:
   s.run('CREATE INDEX IF NOT EXISTS FOR (v:'+name+') ON (v.id)').consume()
  for name in ('Tag','TagClass','Country'):
   s.run('CREATE INDEX IF NOT EXISTS FOR (v:'+name+') ON (v.name)').consume()
  s.run('call db.awaitIndexes(240)').consume()
  labels=['','KNOWS','HAS_CREATOR','REPLY_OF','IS_LOCATED_IN','CONTAINER_OF','HAS_MODERATOR','HAS_MEMBER','LIKES','HAS_TAG','HAS_INTEREST','STUDY_AT','WORK_AT','IS_PART_OF','IS_LOCATED_IN','HAS_TYPE','IS_SUBCLASS_OF']
  totals=collections.Counter()
  for name,k in E.items():
   a,_,b=name.split('_')
   with subprocess.Popen(['zstd','-dc','input/'+name+'.csv.zst'],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL) as z:
    z.stdout.readline()
    u,v=map(int,z.stdout.readline().split(b'|')[:2]);z.stdout.close()
   rel=labels[k]
   totals[rel]+=m[name]['rows']
   assert scalar(f'MATCH (a:{a} {{id:{u}}})-[:{rel}]->(b:{b} {{id:{v}}}) RETURN count(*)')>0,name
  for rel,n in totals.items():
   assert scalar(f'MATCH ()-[:{rel}]->() RETURN count(*)')==n,rel
  print('PASS 3181724 vertices, 17256038 edges, id indexes, 23 endpoint probes and',len(totals),'relationship totals')
 g.close()
