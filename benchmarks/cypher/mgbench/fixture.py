"""Create the same mgbench Demo and CRUD graph on two fresh instances."""
import hashlib
import json
import os
import random
import time
from io import StringIO

import psycopg2
from neo4j import GraphDatabase
import helpers  # initialize the upstream workload registry before importing Demo
from benchmark_context import BenchmarkContext
from workloads.demo import Demo


def connect_neo():
    return GraphDatabase.driver(f"bolt://127.0.0.1:{os.environ['NEO_PORT']}", auth=None)


def prepare():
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
        cur.execute("SELECT extversion FROM pg_extension WHERE extname='pgadj'")
        print("pgadj",cur.fetchone()[0], pg.server_version)
    with connect_neo() as d, d.session(database='neo4j') as s:
        for i in range(60):
            try:
                d.verify_connectivity()
                break
            except Exception:
                if i == 59: raise
                time.sleep(1)
        print("Neo4j", d.get_server_info().agent)
        for q, p in Demo("default", BenchmarkContext(vendor_name="neo4j")).indexes_generator():
            s.run(q,p).consume()
        s.run('CREATE CONSTRAINT FOR (n:V) REQUIRE n.kid IS UNIQUE').consume()
        s.run("CALL db.awaitIndexes(60)").consume()
        for label,ids in (('NodeA',av), ('NodeB',bv)):
            s.run(f'UNWIND $ids AS i CREATE (:{label} {{id:i}})',ids=ids).consume()
        for i in range(0,len(edges),5000):
            s.run('UNWIND $pairs AS e MATCH (a:NodeA {id:e[0]}),(b:NodeB {id:e[1]}) CREATE (a)-[:EDGE]->(b)',pairs=edges[i:i+5000]).consume()
        if s.run('MATCH ()-[r:EDGE]->() RETURN count(r)').single()[0]!=50000:
            raise ValueError('Demo load failed')
        s.run('UNWIND range(1,100000) AS i CREATE (:V {kid:i,ts:i})').consume()
        for i in range(1,40001,1000):
            s.run('UNWIND range($lo,$hi) AS i MATCH (a:V {kid:i}) UNWIND range(1,25) AS j WITH a,j,1+((i-1+4*j)%40000) AS k MATCH (b:V {kid:k}) CREATE (a)-[:R {ts:j}]->(b)',lo=i,hi=i+999).consume()
        if s.run('MATCH (:V)-[r:R]->(:V) RETURN count(r)').single()[0] != 1000000:
            raise ValueError('V load failed')
        print('READY',time.ctime())
