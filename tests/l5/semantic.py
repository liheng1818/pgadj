"""MERGE and map parameter semantics, including repeated inputs."""
from fixture import *
import json
assert __debug__
def write(q,params=None):
    c.execute("select * from pgadj.cypher_write('sfadj',%s,%s::jsonb)",(q,json.dumps(params or {})))
    return c.fetchone()
r=write("UNWIND [201,202,201] AS k MERGE (p:Person {id:k}) ON CREATE SET p.creationDate=1 ON MATCH SET p.creationDate=p.creationDate+1 RETURN p.id,p.creationDate ORDER BY p.id")
assert r==(2,0,0,0,3,[[201,2],[201,2],[202,1]]),r
assert write("UNWIND [] AS k MERGE (p:Person {id:k}) RETURN count(*)")[-1]==[[0]]
print("PASS MERGE repeated and empty inputs")
q="UNWIND [201,202,201] AS k MATCH (a:Person {id:101}),(b:Person {id:k}) MERGE (a)-[r:KNOWS]->(b) RETURN count(*)"
assert write(q)==(0,2,0,0,0,[[3]])
assert write(q)==(0,0,0,0,0,[[3]])
print("PASS MERGE relationship with bound endpoints")
q="MATCH (p:Person {id:201}) SET p += $patch RETURN p.firstName,p.lastName,p.creationDate"
assert write(q,{'patch':{'firstName':'中文','lastName':'ABC'}})[-1]==[['中文','ABC',2]]
assert write(q,{'patch':{}})[-1]==[['中文','ABC',2]]
assert write(q,{'patch':{'firstName':None}})[-1]==[[None,'ABC',2]]
assert write("MATCH (p:Person {id:201}) SET p += {firstName:'New',lastName:null} RETURN p.firstName,p.lastName")[-1]==[['New',None]]
print("PASS parameter map, empty patch, omitted field preserved, null removal")
r=write("UNWIND $rows AS row MATCH (p:Person {id:row.id}) SET p.lastName=row.val RETURN {id:p.id,s:p.lastName} ORDER BY p.id",{'rows':[{'val':'x','id':201},{'val':'y','id':202}]})
assert r[-1]==[[{'id':201,'s':'x'}],[{'id':202,'s':'y'}]],r
try:write(q,{'patch':{'firstName':'rollback','not_in_model':1}})
except psycopg2.Error:pass
else:raise AssertionError()
assert write(q,{'patch':{}})[-1]==[['New','x',2]]
print("PASS list of maps, map projection and atomic failure on unknown property")
