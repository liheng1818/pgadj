SAVEPOINT endpoint_guard;
SELECT pg_temp.expect(id=103,'new endpoint')
FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101}),(b:Person {id:102})
 CREATE (z:Person {id:103}) CREATE (b)-[:KNOWS]->(z)
 CREATE (b)-[:KNOWS]->(z) CREATE (a)-[:KNOWS]->(z) RETURN z.id$$) AS t(id bigint);
DO $test$
DECLARE
  sql text:=$q$SELECT * FROM pgadj.cypher('demo',
    $$WITH [103,103,null] AS ids MATCH (s:Person {id:101})-[:KNOWS]->(m:Person)-[:KNOWS]->(v:Person)
    WHERE v.id IN ids RETURN count(*)$$) AS t(n bigint)$q$;
  plan json;
  n bigint;
BEGIN
  EXECUTE sql INTO n;
  PERFORM pg_temp.expect(n=2,'default optimizer keeps parallel edges');
  -- Isolate the guard even if this three-node graph chooses a different arm order.
  SET LOCAL pgadj.enable_pattern_search=off;
  EXECUTE sql INTO n;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO plan;
  PERFORM pg_temp.expect(n=2 AND plan::text LIKE '%EndpointGuard%' AND
     (plan#>>'{0,Plan,Endpoint guard rejects}')::int>0,'parallel edges and redundant keys');
  EXECUTE replace(sql,'103,103,null','null') INTO n;
  PERFORM pg_temp.expect(n=0,'only null');
  SET LOCAL pgadj.enable_endpoint_guard=off;
  EXECUTE sql INTO n;
  PERFORM pg_temp.expect(n=2,'unguarded traversal');
END $test$;
ROLLBACK TO endpoint_guard;
\echo PASS I5 reverse guard, null keys, duplicate keys and parallel edges
