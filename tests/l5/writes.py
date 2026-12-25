"""L4-A..H write pipeline, including original templates and rollback."""
from fixture import *
import json,sys,subprocess
assert __debug__
def write(q,params=None):
    c.execute("select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)",(q,json.dumps(params or {})))
    return c.fetchone()
def bad(q):
    c.execute('savepoint invalid')
    try:write(q)
    except psycopg2.Error as e:
        print('expected rejection',e.diag.message_primary)
        c.execute('rollback to invalid')
        return
    raise AssertionError(q)
c.execute('begin')
bad("CREATE (a:Unknown {id:9})")
bad("MATCH (a:Person {id:101}) SET b.firstName='no'")
c.execute('commit')
print('PASS A scope and label validation')
q="MATCH (a:Person {id:$a}),(b:Person {id:$b}) CREATE (a)-[r:KNOWS {creationDate:55}]->(b) RETURN r.creationDate"
assert write(q,{'a':101,'b':102})==(0,1,0,0,0,[[55]])
assert write("CREATE (p:Person {id:9001,firstName:'Ana'}) RETURN p.id")[-1]==[[9001]]
print('PASS B vertex, typed edge and read-your-writes')
assert write("MATCH (p:Person {id:9001}) SET p.firstName='新名' RETURN p.firstName")[-1]==[['新名']]
assert write("MATCH (p:Person {id:9001}) REMOVE p.firstName RETURN p.firstName")[-1]==[[None]]
assert write("MATCH (:Person {id:101})-[r:KNOWS]->(:Person {id:102}) SET r.creationDate=456 RETURN count(*)")[4:]==(2,[[2]])
assert write("MATCH (:Person {id:101})-[r:KNOWS]->(:Person {id:102}) REMOVE r.creationDate RETURN r.creationDate")[-1]==[[None],[None]]
print('PASS C vertex and edge SET and REMOVE')
c.execute('begin')
bad("MATCH (p:Person {id:101}) DELETE p")
c.execute('commit')
assert write("MATCH (:Person {id:101})-[r:KNOWS]->(:Person {id:102}) DELETE r RETURN count(*)")[3:]==(2,0,[[2]])
print('PASS D parallel edge delete and restrict')
assert write("MERGE (p:Person {id:9002}) ON CREATE SET p.firstName='first' ON MATCH SET p.firstName='second' RETURN p.firstName")[-1]==[['first']]
assert write("MERGE (p:Person {id:9002}) ON CREATE SET p.firstName='first' ON MATCH SET p.firstName='second' RETURN p.firstName")[-1]==[['second']]
print('PASS MERGE')
c.execute('begin')
bad("CREATE (a:Person {id:9999}) WITH a CREATE (b:Person {id:9999})")
c.execute('select count(*) from vertex where id=9999')
assert c.fetchone()==(0,)
c.execute('rollback')
print('PASS G rollback across WITH')
subprocess.run([sys.executable,'bench_write.py','pg','1','fixture'],check=True)
print('PASS E/F all update and delete templates')
pg=json.load(open('build/pg-fixture.json'))
neo=json.load(open('results/neo-ldbc.json'))[:26]
assert len(pg)==len(neo)==26
assert [a[:3]+a[4:] for a in pg]==[b[:3]+b[4:] for b in neo]
print('PASS H parent labels, original statement hashes, counts and scalar results')
subprocess.run([sys.executable,'bench_write.py','pg09','1','fixture'],check=True)
native=json.load(open('build/pg09-fixture.json'))
assert len(set(a[4] for a in native))==16
assert [a[:3]+a[4:] for a in native]==[b[:3]+b[4:] for b in neo]
print('PASS 0.9 unified API, 16 LDBC templates, 26 transitions, both adjacency directions and heap deltas')

c.execute("begin")
for i in range(2):
    assert write("MATCH (a:Person {id:101}),(b:Person {id:9001}) MERGE (a)-[k:KNOWS]->(b) ON CREATE SET k.creationDate=101 ON MATCH SET k.creationDate=102 RETURN k.creationDate")[-1]==[[101+i]]
bad("MATCH (a:Person {id:101}),(b:Tag {id:1}) CREATE (a)-[:KNOWS]->(b)")
c.execute("rollback")
print("PASS edge MERGE, typed endpoint rejection")
c.execute("begin")
c.execute("""explain (analyze, format json) select * from pgadj.cypher_write('sfadj',
      'UNWIND [101,102] AS k MATCH (p:Person {id:k}) SET p.lastName=$v RETURN count(*)',
      '{"v":"check"}')""")
plan=c.fetchone()[0][0]['Plan']
assert 'GraphSetProperty' in plan['Operators'] and 'GraphEager' in plan['Operators']
c.execute("select count(*) from vertex where ln='check'")
assert c.fetchone()==(2,)
c.execute("rollback")
print('PASS EXPLAIN ANALYZE',plan['Operators'])
