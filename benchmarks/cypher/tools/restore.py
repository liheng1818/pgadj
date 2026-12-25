import json
import os
import sys
import time

import duckdb

en = sys.argv[1] == "pg"
path = sys.argv[2]
nodes = set()
edges = set()
for l in open(path):
    r = tuple(map(int, l.split()))
    if len(r) == 1:
        nodes.add(r[0])
    else:
        edges.add(r)
orig = {}
cn = duckdb.connect()
cn.execute("set threads=1;set memory_limit='512MB';set preserve_insertion_order=false")
if nodes:
    cn.execute("create table n(i bigint)")
    cn.execute("insert into n select unnest(?)", [list(nodes)])
    for i, kind, ver, ts, x in cn.sql(
        """select oid,kind,ver,ts,coalesce(x,'') from read_csv('work/nodes.tsv',header=false,delim='\t',columns={'oid':'BIGINT','kind':'BIGINT','ver':'BIGINT','ts':'BIGINT','x':'VARCHAR'}) join n on oid=i"""
    ).fetchall():
        orig[i] = dict(id=i, kind=kind, ver=ver, ts=ts, x=x)
if edges:
    cn.execute("create table e(i bigint,j bigint,h bigint)")
    cn.execute(
        "insert into e select unnest(?),unnest(?),unnest(?)",
        list(map(list, zip(*edges))),
    )
    for s, k, b, v, ver, ts, x in cn.sql(
        """select s,k-123456789,b,v,ver,ts,coalesce(x,'') from read_csv('work/edges.tsv',header=false,delim='\t',columns={'s':'BIGINT','k':'BIGINT','b':'BIGINT','v':'BIGINT','ver':'BIGINT','ts':'BIGINT','x':'VARCHAR'}) join e on s=i and k=123456789+j and b=h"""
    ).fetchall():
        orig[(s, k, b)] = dict(s=s, b=b, v=v, ver=ver, ts=ts, x=x)
cn.close()
print("Restoring", len(nodes), len(edges), "initially present", len(orig), flush=True)
if en:
    import psycopg2

    db = psycopg2.connect("dbname=lb")
    cur = db.cursor()
    cur.execute("LOAD 'pgadj';SET statement_timeout='60s'")
else:
    from neo4j import GraphDatabase

    db = GraphDatabase.driver(os.environ["BOLT_URL"], auth=None)
    sess = db.session()


def run(q, batch):
    if not batch:
        return
    for i in range(0, len(batch), 500):
        rows = batch[i : i + 500]
        if en:
            for p in rows:
                cur.execute(
                    "SELECT * FROM pgadj.cypher('lb',%s,%s::jsonb) AS t(v bigint)",
                    (q, json.dumps(p)),
                )
        else:
            sess.run(
                "UNWIND $items AS elt " + q.replace("$", "elt."), items=rows
            ).consume()


run(
    "MATCH (n:LBObject {oid:$id}) DELETE n",
    [dict(id=i) for i in nodes if i not in orig],
)
run(
    "MERGE (n:LBObject {oid:$id}) SET n.kind=$kind, n.ver=$ver,n.ts=$ts,n.data64=$x RETURN n.oid",
    [orig[i] for i in nodes if i in orig],
)
for k in [0, 1]:
    run(
        "MATCH (a:LBKey {kid:$s})-[r:LB%d]->(b:LBKey {kid:$b}) DELETE r" % k,
        [dict(s=s, b=b) for s, t, b in edges if t == k and (s, t, b) not in orig],
    )
    run(
        "MATCH (a:LBKey {kid:$s})-[r:LB%d]->(b:LBKey {kid:$b}) SET r.ts=$ts,r.vis=$v,r.ver=$ver,r.data64=$x RETURN r.vis"
        % k,
        [orig[e] for e in edges if e[1] == k and e in orig],
    )
run(
    "MATCH (n:LBCounter {sid:1}) SET n.lastId=$id RETURN n.lastId",
    [dict(id=int(os.environ["LB_NODES"]) + 1)],
)
if en:
    db.commit()
else:
    sess.close()
db.close()
print("Restored", time.ctime())
