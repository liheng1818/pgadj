"""Stream a shared vertex/edge sequence into isolated pgadj and Neo4j graphs."""
from collections import defaultdict,deque
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
from datetime import datetime, timezone
import csv
import hashlib
import json
from pathlib import Path
import random
import re
import time

import psycopg2
from psycopg2.extras import execute_values, Json

from catalog import directory
from fixture import chunks
from search_indexes import create_indexes
from import_data import ldbc_graph,pokec_graph


def safe(name):
    if not re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*',name):
        raise ValueError(f'Unsupported schema identifier {name!r}')
    return name


def records(path):
    with path.open(encoding='utf-8') as f:
        for line in f:
            if line.strip():
                yield json.loads(line)


def file_graph(root):
    # The physical vertex ID is the line number starting at 1. It is distinct
    # from the application's id property, which may repeat between labels.
    if (root/'vertices.jsonl').exists():
        return records(root/'vertices.jsonl'),records(root/'edges.jsonl')
    def vertices():
        with (root/'users.csv').open(encoding='utf-8-sig') as src:
            for i,row in enumerate(csv.DictReader(src),1):
                if int(row['id'])!=i:
                    raise ValueError('users.csv must be ordered by dense IDs starting at 1')
                row['id']=i
                if row.get('age'):
                    row['age']=int(row['age'])
                yield ['User'],{k:v for k,v in row.items() if v!=''}
    def edges():
        with (root/'friendships.csv').open(encoding='utf-8-sig') as src:
            for r in csv.DictReader(src):
                yield int(r['user_id']),int(r['friend_id']),'Friend',{}
    return vertices(),edges()


def ldbc_sample():
    vertices=[
        (['Person'],dict(id=1,firstName='Alice',lastName='A')),
        (['Person'],dict(id=2,firstName='Bob',lastName='B')),
        (['Person'],dict(id=3,firstName='Carol',lastName='C')),
        (['City','Place'],dict(id=4,name='City')),
        (['Country','Place'],dict(id=5,name='X')),
        (['Country','Place'],dict(id=6,name='Y')),
        (['Tag'],dict(id=7,name='Graph')),
        (['TagClass'],dict(id=8,name='Topic')),
        (['Forum'],dict(id=9,title='Forum')),
        (['Post','Message'],dict(id=10,creationDate='2020-01-10T12:00:00',content='post',length=4,language='en')),
        (['Comment','Message'],dict(id=11,creationDate='2020-01-11T13:00:00',content='hi',length=2)),
        (['Company','Organisation'],dict(id=12,name='Office')),
        (['University','Organisation'],dict(id=13,name='School')),
        (['Tag'],dict(id=14,name='Systems')),
        (['Post','Message'],dict(id=15,creationDate='2020-01-09T01:00:00',content='topic',length=5,language='en')),
        (['Comment','Message'],dict(id=16,creationDate='2020-01-12T13:00:00',content='reply',length=5)),
        (['City','Place'],dict(id=17,name='East')),
        (['City','Place'],dict(id=18,name='West')),
        (['Country','Place'],dict(id=19,name='Z')),
        (['Person'],dict(id=20,firstName='Dave',lastName='D')),
        (['Post','Message'],dict(id=21,creationDate='2020-01-12T02:00:00',content='other',length=5,language='en')),
        (['TagClass'],dict(id=22,name='Root')),
    ]
    for labels,props in vertices:
        if 'Person' in labels:
            props['creationDate']='2018-01-01T01:00:00'
    edges=[(1,2,'KNOWS'),(2,3,'KNOWS'),(2,4,'IS_LOCATED_IN'),(1,4,'IS_LOCATED_IN'),
           (3,18,'IS_LOCATED_IN'),(4,5,'IS_PART_OF'),(7,8,'HAS_TYPE'),(10,7,'HAS_TAG'),
           (11,10,'REPLY_OF'),(10,2,'HAS_CREATOR'),(11,3,'HAS_CREATOR'),(9,10,'CONTAINER_OF'),
           (9,2,'HAS_MEMBER'),(9,2,'HAS_MODERATOR'),(1,10,'LIKES'),(2,12,'WORK_AT'),(12,5,'IS_LOCATED_IN'),
           (2,13,'STUDY_AT'),(13,4,'IS_LOCATED_IN'),(1,7,'HAS_INTEREST'),(3,7,'HAS_INTEREST'),
           (10,5,'IS_LOCATED_IN'),(11,6,'IS_LOCATED_IN'),(10,14,'HAS_TAG'),(11,14,'HAS_TAG'),
           (15,1,'HAS_CREATOR'),(15,7,'HAS_TAG'),(16,15,'REPLY_OF'),(16,2,'HAS_CREATOR'),
           (17,6,'IS_PART_OF'),(18,19,'IS_PART_OF'),(20,17,'IS_LOCATED_IN'),(20,2,'KNOWS'),
           (2,15,'LIKES'),(21,3,'HAS_CREATOR'),(21,5,'IS_LOCATED_IN'),(8,22,'IS_SUBCLASS_OF')]
    attrs={'WORK_AT':{'workFrom':2010},'HAS_MEMBER':{'joinDate':'2019-02-01T00:00:00'},
           'LIKES':{'creationDate':'2020-01-12T11:45:00'}}
    return vertices,[(s,t,r,attrs.get(r,{})) for s,t,r in edges]


def search_graph(obj, edge_index, vector):
    n,m=obj._nodes_count,obj._edges_count
    def props(i):
        if vector:
            return dict(id=i,vector=obj._get_random_vector())
        return dict(id=i,title=obj._get_random_title(),category=obj._get_random_category(),
                    content=obj._get_random_content())
    def nodes():
        for i in range(n):
            yield ['Node'],dict(id=i) if edge_index else props(i)
    def edges():
        for i in range(m):
            yield 1+obj._get_random_node(),1+obj._get_random_node(),'Edge',props(i) if edge_index else {}
    return nodes(),edges()


def dataset(case,obj,config):
    sample=config['fixture']=='sample'
    name=case.suite
    if name.startswith(('pokec','ldbc')) and not sample:
        root=directory(config,case)
        if (root/'vertices.jsonl').is_file() or (root/'users.csv').is_file():
            return file_graph(root)
        if name.startswith('ldbc'):
            return ldbc_graph(root,name=='ldbc_bi')
        return pokec_graph(root/obj.URL_FILE[case.variant].split('/')[-1])
    if name.startswith('ldbc'):
        return ldbc_sample()
    if name.startswith('pokec'):
        # Low-degree, irregular directed graph. No dependence on online data.
        n=obj._num_vertices
        rng=random.Random(config['seed'])
        edges=set()
        for s in range(1,n+1):
            dest={1+s%n,1+(s-2)%n}
            dest.update(rng.sample(range(1,n+1),1+s%3))
            edges.update((s,t) for t in dest if s!=t)
        return [(['User'],dict(id=i,age=12+i%50,gender='male' if i%2 else 'female'))
                for i in range(1,n+1)],[(a,b,'Friend',{}) for a,b in sorted(edges)]
    if name=='demo':
        n=32 if sample else 10000
        return [(['Node'+k],{'id':i}) for k in 'AB' for i in range(n)],[
            (random.randrange(n)+1,random.randrange(n)+1+n,'EDGE',{}) for _ in range(n*5)]
    if name=='hub_edge_rewrite':
        h,u=(4,32) if sample else (obj.HUBS,obj.USERS)
        def nodes():
            for i in range(1,h+1):
                yield ['Hub'],dict(id=i)
            for i in range(1,u+1):
                yield ['User'],dict(id=i)
        return nodes(),((i+h,j,'LINKED_TO',{}) for i in range(1,u+1) for j in range(1,h+1))
    if name.startswith(('text_search','vector_search')):
        return search_graph(obj,'edge_index' in name,name.startswith('vector'))
    if name=='load_parquet':
        return [],[]
    n=32 if sample else obj.CARDINALITY
    if name=='supernode':
        return [(['Supernode'],{'id':1})]+[(['Node'],{'id':i}) for i in range(n)],[
            (i+2,1,'EDGE',{}) for i in range(n)]
    if name=='cartesian':
        return ((['Node'],dict(id=i,id2=i)) for i in range(n)),[]
    if name=='high_write_set_property':
        return ((['Node'],{f'prop{j}':i for j in range(1,21)}) for i in range(n)),[]
    raise ValueError(name)


def epoch(props):
    if 'creationDate' in props:
        if 'mgEpoch' in props:
            raise ValueError('Reserved property mgEpoch')
        dt=datetime.fromisoformat(props['creationDate'].replace('Z','+00:00'))
        if not dt.tzinfo:
            dt=dt.replace(tzinfo=timezone.utc)
        return dict(props,mgEpoch=int(dt.timestamp()*1000))
    return props


class Loader:
    """Bound in-flight batches and finish all vertices before submitting edges."""
    def __init__(self,pool,neo,workers):
        self.pool,self.neo,self.workers=pool,neo,workers
        self.pending=deque()

    def write(self,table,rows,commands):
        with closing(psycopg2.connect()) as db,db,db.cursor() as cur:
            execute_values(cur,f'INSERT INTO {table} VALUES %s',rows,page_size=1000)
        with self.neo.session(database='neo4j') as session:
            session.execute_write(self.send,commands)

    @staticmethod
    def send(tx,commands):
        for query,params,edge in commands:
            counters=tx.run(query,r=params).consume().counters
            count=counters.relationships_created if edge else counters.nodes_created
            if count!=len(params):
                raise ValueError(f'Neo4j created {count} of {len(params)} rows')

    def submit(self,table,rows,commands):
        if len(self.pending)>=self.workers:
            self.pending.popleft().result()
        self.pending.append(self.pool.submit(self.write,table,rows,commands))

    def flush(self):
        while self.pending:
            self.pending.popleft().result()


def stage(case,obj,config,graph,neo):
    safe(graph)
    v,e='v_'+graph,'e_'+graph
    tick=time.monotonic()
    labels,rels={},{}
    digest=hashlib.sha256()
    nodes,edges=dataset(case,obj,config)
    def label_id(names):
        if not names:
            raise ValueError('Vertex labels are required')
        return labels.setdefault(tuple(sorted(map(safe,names))),len(labels)+1)
    def type_id(kind):
        return rels.setdefault(safe(kind),len(rels)+1)
    nv=ne=0
    pokec_undo=case.suite=="pokec"
    with (closing(psycopg2.connect()) as db,db,db.cursor() as cur,neo.session(database='neo4j') as s,
          ThreadPoolExecutor(max_workers=config['import_workers']) as pool):
        loader=Loader(pool,neo,config['import_workers'])
        cur.execute(f"""LOAD 'pgadj';
            CREATE TABLE {v}(vid bigint PRIMARY KEY,label_id int NOT NULL,id bigint,age bigint,
                             gender text,pgadj_props jsonb);
            CREATE TABLE {e}(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,
                             type_id int NOT NULL,ts bigint,pgadj_props jsonb)""")
        db.commit()
        s.run('CREATE CONSTRAINT mg_import FOR (n:MGImport) REQUIRE n.mg_seq IS UNIQUE').consume()
        s.run('CALL db.awaitIndexes(120)').consume()
        for batch in chunks(nodes):
            rows=[]
            bylabel=defaultdict(list)
            for names,props in batch:
                if case.suite=='ldbc_interactive':
                    props=epoch(props)
                if pokec_undo and (list(names)!=['User'] or 'property' in props):
                    pokec_undo=False
                if 'mg_seq' in props or 'MGImport' in names:
                    raise ValueError('Reserved import name')
                nv+=1
                bylabel[tuple(names)].append([nv,props])
                extra={k:v for k,v in props.items() if k not in ('id','age','gender') and v is not None}
                rows.append((nv,label_id(names),props.get('id'),props.get('age'),props.get('gender'),Json(extra)))
            digest.update(json.dumps(batch,sort_keys=True).encode())
            commands=[]
            for names,params in bylabel.items():
                spec=':'.join(chr(96)+safe(label)+chr(96) for label in names)
                commands.append((f'UNWIND $r AS x CREATE (n:MGImport:{spec} {{mg_seq:x[0]}}) SET n += x[1]',params,False))
            loader.submit(v,rows,commands)
        loader.flush()
        for batch in chunks(edges):
            rows=[]
            bytype=defaultdict(list)
            for a,b,kind,props in batch:
                if case.suite=='ldbc_interactive':
                    props=epoch(props)
                if pokec_undo and kind!='Friend':
                    pokec_undo=False
                if not (1<=a<=nv and 1<=b<=nv):
                    raise ValueError(f'Unknown endpoint {a} {b}')
                ne+=1
                rows.append((ne,a,b,type_id(kind),None,Json(props)))
                bytype[kind].append([a,b,props])
            digest.update(json.dumps(batch,sort_keys=True).encode())
            commands=[]
            for kind,params in bytype.items():
                query=('UNWIND $r AS x MATCH (a:MGImport {mg_seq:x[0]}),(b:MGImport {mg_seq:x[1]}) '
                       'CREATE (a)-[r:'+kind+']->(b) SET r += x[2]')
                commands.append((query,params,True))
            loader.submit(e,rows,commands)
        loader.flush()
        if case.suite.startswith('pokec'):
            label_id(['UserTemp'])
            label_id(['Empty'])
            label_id([f'L{i}' for i in range(1,8)])
            type_id('Temp')
            type_id('TempEdge')
        if case.suite.startswith('ldbc'):
            type_id('IS_SUBCLASS_OF')
        if case.suite=='load_parquet':
            label_id(['Person'])
            label_id(['Reserve'])
        if config['fixture']=='upstream' and case.suite.startswith(('ldbc','pokec')):
            size=obj.SIZES[case.variant]
            if size['vertices']>1 and (nv,ne)!=(size['vertices'],size['edges']):
                raise ValueError(f'Expected {size}, got {nv} nodes and {ne} edges')
        if nv:
            s.run('MATCH (n:MGImport) CALL (n) { REMOVE n:MGImport, n.mg_seq } IN TRANSACTIONS OF 5000 ROWS').consume()
        s.run('DROP CONSTRAINT mg_import').consume()
        mapping=defaultdict(list)
        for group,i in labels.items():
            for key in group:
                mapping[key].append(i)
        for label in mapping:
            if label not in ('Empty','UserTemp') and not label.startswith('L'):
                s.run(f'CREATE INDEX IF NOT EXISTS FOR (n:{label}) ON (n.id)').consume()
        create_indexes(cur,s,case,graph,config)
        if case.suite=='high_write_set_property':
            for i in range(1,21):
                cur.execute(f"CREATE INDEX ON {v} ((pgadj_props->>'prop{i}'))")
                s.run(f'CREATE INDEX IF NOT EXISTS FOR (n:Node) ON (n.prop{i})').consume()
        s.run('CALL db.awaitIndexes(120)').consume()
        cur.execute(f'CREATE INDEX ON {v}(id); ANALYZE {v}; ANALYZE {e}')
        limit=nv+min(65536+3*nv, max(4096, 120*config['count']*config['repeat']*len(config['threads'])))
        if case.suite.startswith('pokec') and (config['duration'] or config['calibrate']):
            limit=65536+4*nv
        if case.suite=='load_parquet':
            limit=max(limit,config.get('parquet_rows',12)*config['count']*config['repeat']*len(config['threads'])+1)
            # Empty C32 graphs cannot reserve capacity directly. Bootstrap with
            # temporary rows, then remove them before the timed import.
            reserve=max(1,(limit-65536+2)//3)
            limit+=reserve
            cur.execute(f'INSERT INTO {v}(vid,label_id,id) SELECT i,2,i FROM generate_series(1,%s) i',(reserve,))
        cur.execute(f"SELECT pgadj._build(%s,'{v}'::regclass,'{e}'::regclass,NULL,'C32',1,'ts',NULL,'{{}}',%s)",(graph,limit))
        for name,ids in mapping.items():
            cur.execute("""INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
                           VALUES (%s,%s,%s,'id','{id,age,gender}','{id,age,gender}')""",(graph,name,ids))
        for name,i in rels.items():
            cur.execute("""INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label)
                           VALUES (%s,%s,%s,'Entity','Entity')""",(graph,name,i))
        if case.suite=='load_parquet':
            cur.execute("SELECT * FROM pgadj.cypher(%s,'MATCH (r:Reserve) DELETE r','{}') AS t(z jsonb)",(graph,))
        cur.execute(f'SELECT (SELECT count(*) FROM {v}), (SELECT count(*) FROM {e})')
        if cur.fetchone()!=(nv,ne) or s.run('MATCH (n) RETURN count(n)').single()[0]!=nv or s.run(
                'MATCH ()-[r]->() RETURN count(r)').single()[0]!=ne:
            raise ValueError('Incorrect import counts')
    return dict(graph=graph,pokec_undo=pokec_undo,vertices=nv,edges=ne,sha256=digest.hexdigest(),seconds=time.monotonic()-tick,
                labels={str(value):key for key,value in labels.items()},types={str(v):k for k,v in rels.items()})
