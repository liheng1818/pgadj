SAVEPOINT distance_set;
DO $test$
DECLARE
  sql text:=$q$SELECT * FROM pgadj.cypher('demo',
    $$UNWIND [1,2,3,4,5,6,7,8] AS j MATCH (a:Person {id:101}),(b:Person {id:102})
      WITH a,b MATCH p=shortestPath((a)-[:KNOWS*1..4]-(b))
      WITH min(length(p)) AS d,b ORDER BY d,b.name LIMIT 1 RETURN d$$) AS t(d bigint)$q$;
  p json;
  n bigint;
BEGIN
  EXECUTE sql INTO n;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO p;
  PERFORM pg_temp.expect(n=1 AND p::text LIKE '%DistanceSetBFS%' AND
      (p#>>'{0,Plan,Distance layer cutoffs}')::int=1,'shared distance wave');
  EXECUTE split_part(sql,'WITH min',1)||'RETURN sum(length(p))$$) AS t(n bigint)' INTO n;
  PERFORM pg_temp.expect(n=8,'replay target bag');
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||replace(sql,'shortestPath','allShortestPaths') INTO p;
  PERFORM pg_temp.expect(p::text NOT LIKE '%DistanceSetBFS%','keep path multiplicity');
  SET LOCAL pgadj.enable_distance_fusion=off;
  EXECUTE sql INTO n;
  PERFORM pg_temp.expect(n=1,'reference distance result');
END $test$;
-- Two tied direct neighbors straddle the limit. The third has distance 2.
-- Repeating every target must not make one group satisfy SKIP + LIMIT alone.
SELECT pg_temp.expect(id=104,'deeper destination') FROM pgadj.cypher('demo',
  $$MATCH (a:Person {id:101}),(b:Person {id:102})
    CREATE (c:Person {id:103}) CREATE (d:Person {id:104})
    CREATE (a)-[:KNOWS]->(c) CREATE (b)-[:KNOWS]->(d) RETURN d.id$$) AS t(id bigint);
SET LOCAL pgadj.enable_distance_fusion=on;
SELECT pg_temp.expect(id=103 AND d=1,'cutoff retains all tied winners')
FROM pgadj.cypher('demo',$$UNWIND [1,2,3,4] AS i
  MATCH (a:Person {id:101}),(b:Person) WHERE a<>b
  WITH a,b MATCH p=shortestPath((a)-[:KNOWS*1..4]->(b))
  WITH min(length(p)) AS d,b ORDER BY d,b.id DESC LIMIT 1 RETURN b.id,d$$) AS t(id bigint,d bigint);
SELECT pg_temp.expect(id=104 AND d=2,'count distinct targets before skip')
FROM pgadj.cypher('demo',$$UNWIND [1,2,3,4] AS i
  MATCH (a:Person {id:101}),(b:Person) WHERE a<>b
  WITH a,b MATCH p=shortestPath((a)-[:KNOWS*1..4]->(b))
  WITH min(length(p)) AS d,b ORDER BY d,b.id DESC SKIP 2 LIMIT 1 RETURN b.id,d$$) AS t(id bigint,d bigint);
ROLLBACK TO distance_set;
\echo PASS I1 bound distance sets, depth cutoff, bag semantics and fallback
