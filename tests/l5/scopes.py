"""Shared write prefixes, lock wait recheck and physical vs logical cardinality."""
from fixture import *
from concurrent.futures import ThreadPoolExecutor
import time,json
assert __debug__
second=psycopg2.connect('')
second.autocommit=True
y=second.cursor()
y.execute("load 'pgadj';set lock_timeout='3s'")
def write(cur,q,params=None):
    cur.execute("select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)",(q,json.dumps(params or {})))
    return cur.fetchone()
def explain(q):
    c.execute("explain (analyze,format json) select * from pgadj.cypher_write('sfadj',%s)",(q,))
    return c.fetchone()[0][0]['Plan']
write(c,"CREATE (p:Person {id:300,creationDate:1})-[:KNOWS {creationDate:2}]->(q:Person {id:301,creationDate:3})")
route="""MATCH (s:Person {id:$id})-[r:KNOWS]->(p:Person)
         WITH p,r SET p.creationDate=p.creationDate+1, r.creationDate=r.creationDate+1
         RETURN p.creationDate,r.creationDate"""
c.execute("begin")
assert write(c,route,{'id':101})[-1]==[[21,124]]
assert write(y,route,{'id':300})[-1]==[[4,3]]
with ThreadPoolExecutor(1) as pool:
    f=pool.submit(write,y,route,{'id':101})
    for _ in range(150):
        c.execute('select cardinality(pg_blocking_pids(%s))',(second.get_backend_pid(),))
        if c.fetchone()[0]:break
        time.sleep(.01)
    else:raise AssertionError("writer did not wait")
    c.execute('commit')
    assert f.result(timeout=4)[-1]==[[22,125]]
print("PASS concurrent traversal WITH SET, edge and vertex lock recheck")
c.execute("begin")
assert write(c,"UNWIND [101,102] AS k MATCH (p:Person {id:k}) SET p.firstName='batch' RETURN count(*)")[-1]==[[2]]
assert write(y,"UNWIND [301,300] AS k MATCH (p:Person {id:k}) SET p.firstName='ok' RETURN count(*)")[-1]==[[2]]
c.execute("rollback")
print("PASS disjoint UNWIND before rollback")
p=explain("UNWIND [101,102] AS k MATCH (p:Person {id:k}) SET p.lastName='changed' RETURN count(*)")
assert p['Locked write targets']==2 and p['Heap write batches']==1,p
q="UNWIND [1,2,3,4] AS x MATCH (a:Person {id:101})-[r:KNOWS]->(b:Person {id:102}) DETACH DELETE a,b RETURN count(*)"
c.execute("begin")
p=explain(q)
assert [p[k] for k in ('Delete vertex inputs','Unique detach expands','Unique edge deletes')]==[8,2,1],p
c.execute("rollback")
assert write(c,q)==(0,0,2,1,0,[[4]])
print("PASS 8 vertex inputs -> 2 expands -> 1 EID, RETURN count 4")
