"""Create the same mgbench Demo and CRUD graph on two fresh instances."""
import hashlib
import json
import os
import random
import time
from io import StringIO
from itertools import islice
from layout import layout

import psycopg2
from neo4j import GraphDatabase
import helpers  # initialize the upstream workload registry before importing Demo
from benchmark_context import BenchmarkContext
from workloads.demo import Demo


def connect_neo():
    return GraphDatabase.driver(f"bolt://127.0.0.1:{os.environ['NEO_PORT']}", auth=None,
                                max_connection_pool_size=max(100,int(os.getenv('PG_MAX_CONNECTIONS','100'))))


def load_demo():
    random.seed(2026)
    generated = Demo("default", BenchmarkContext(vendor_name="neo4j")).dataset_generator()
    av = [p['id'] for q, p in generated if 'CREATE (:NodeA' in q]
    bv = [p['id'] for q, p in generated if 'CREATE (:NodeB' in q]
    edges = [(p['A_id'], p['B_id']) for q, p in generated if 'A_id' in p]
    if av != list(range(10000)) or bv != av or len(edges) != 50000:
        raise ValueError("Unexpected upstream Demo")
    print("Demo input", hashlib.sha256(json.dumps(generated).encode()).hexdigest())
    with psycopg2.connect() as pg, pg.cursor() as cur:
        cur.execute("""LOAD 'pgadj';
            CREATE TABLE demo_v(vid bigint PRIMARY KEY,label_id int NOT NULL,id bigint,UNIQUE(label_id,id));
            CREATE TABLE demo_e(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,type_id int NOT NULL,ts bigint);
            INSERT INTO demo_v SELECT i+1,1+i/10000,i%10000 FROM generate_series(0,19999) i;""")
        buf = StringIO(''.join(f"{i}\t{a+1}\t{b+10001}\t1\t0\n" for i,(a,b) in enumerate(edges,1)))
        cur.copy_from(buf,'demo_e')
        cur.execute("""ANALYZE demo_v; ANALYZE demo_e;
            SELECT pgadj._build('demo','demo_v'::regclass,'demo_e'::regclass,NULL,'C32',1,'ts',NULL,'{}',22000);
            INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_) VALUES
                ('demo','NodeA','{1}','id','{id}','{id}'),('demo','NodeB','{2}','id','{id}','{id}');
            INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
                VALUES('demo','EDGE',1,'NodeA','NodeB','ts','ts');""")
        cur.execute("""SELECT * FROM pgadj.cypher('demo',$$MATCH (n:NodeA{id: $id}) RETURN n;$$,'{"id":22}'::jsonb) AS t(n pgadj.vertex)""")
        print('pgadj Demo probe',cur.fetchall())
    with connect_neo() as d, d.session(database='neo4j') as s:
        for q, p in Demo("default", BenchmarkContext(vendor_name="neo4j")).indexes_generator():
            s.run(q,p).consume()
        s.run("CALL db.awaitIndexes(60)").consume()
        for label,ids in (('NodeA',av), ('NodeB',bv)):
            s.run(f'UNWIND $ids AS i CREATE (:{label} {{id:i}})',ids=ids).consume()
        for i in range(0,len(edges),5000):
            s.run('UNWIND $pairs AS e MATCH (a:NodeA {id:e[0]}),(b:NodeB {id:e[1]}) CREATE (a)-[:EDGE]->(b)',pairs=edges[i:i+5000]).consume()
        if s.run('MATCH ()-[r:EDGE]->() RETURN count(r)').single()[0]!=50000:
            raise ValueError('Demo load failed')


def chunks(items, size=5000):
    it = iter(items)
    while batch := list(islice(it,size)):
        yield batch


def load_graph(graph):
    p = graph.plan
    with psycopg2.connect() as pg, pg.cursor() as cur, connect_neo() as d, d.session(database='neo4j') as s:
        cur.execute("""LOAD 'pgadj';
            CREATE TABLE v(vid bigint PRIMARY KEY,label_id int NOT NULL,kid bigint UNIQUE,ts bigint);
            CREATE TABLE e(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,
                           type_id int NOT NULL,ts bigint);
            INSERT INTO v SELECT i,1,i,i FROM generate_series(1::bigint,%s::bigint) i""",(p.vertices,))
        s.run('CREATE CONSTRAINT FOR (n:V) REQUIRE n.kid IS UNIQUE').consume()
        s.run("CALL db.awaitIndexes(60)").consume()
        for lo in range(1,p.vertices+1,10000):
            s.run('UNWIND range($lo,$hi) AS i CREATE (:V {kid:i,ts:i})',
                  lo=lo,hi=min(p.vertices,lo+9999)).consume()
        eid = 0
        digest = hashlib.sha256()
        for rows in chunks(graph.edges()):
            # One bounded batch is sent to both engines, including the same timestamps.
            text = ''.join(f"{i}\t{src}\t{dst}\t1\t{ts}\n"
                           for i,(src,dst,ts) in enumerate(rows,eid+1))
            digest.update(text.encode())
            cur.copy_from(StringIO(text),'e')
            counter = s.run('UNWIND $rows AS row MATCH (a:V {kid:row[0]}),(b:V {kid:row[1]}) '
                            'CREATE (a)-[:R {ts:row[2]}]->(b)',rows=rows).consume().counters
            if counter.relationships_created!=len(rows):
                raise ValueError("Neo4j did not import the entire batch")
            eid += len(rows)
            if eid%1000000 == 0:
                print("Loaded",eid,"edges",flush=True)
        if eid!=p.edges:
            raise ValueError("Unexpected edge count")
        cur.execute("""ANALYZE v; ANALYZE e;
            SELECT pgadj._build('lb','v'::regclass,'e'::regclass,NULL,'C32',1,'ts',NULL,'{}',%s);
            INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
                VALUES('lb','V','{1}','kid','{kid,ts}','{kid,ts}');
            INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
                VALUES('lb','R',1,'V','V','ts','ts');
            SELECT (SELECT count(*) FROM v),(SELECT count(*) FROM e)""",(p.max_vid,))
        if cur.fetchone() != (p.vertices,p.edges):
            raise ValueError("pgadj import count mismatch")
        if (s.run("MATCH (n:V) RETURN count(n)").single()[0]!=p.vertices or
                s.run("MATCH ()-[r:R]->() RETURN count(r)").single()[0]!=p.edges):
            raise ValueError("Neo4j import count mismatch")
        print("Graph",p.vertices,p.edges,"active",p.active,"input SHA-256",digest.hexdigest())


def prepare():
    graph = layout()
    with psycopg2.connect() as pg, pg.cursor() as cur:
        cur.execute("CREATE EXTENSION pgadj")
        cur.execute("SHOW max_connections")
        if int(cur.fetchone()[0]) != graph.plan.connections:
            raise ValueError("PostgreSQL connection capacity differs from the plan")
        cur.execute("SELECT extversion FROM pg_extension WHERE extname='pgadj'")
        print("pgadj",cur.fetchone()[0],pg.server_version)
    with connect_neo() as d:
        for attempt in range(60):
            try:
                d.verify_connectivity()
                break
            except Exception:
                if attempt==59:
                    raise
                time.sleep(1)
        print("Neo4j",d.get_server_info().agent)
    if "demo" in graph.plan.names:
        load_demo()
    if set(graph.plan.names) - {"demo"}:
        load_graph(graph)
    print("READY",time.ctime())
