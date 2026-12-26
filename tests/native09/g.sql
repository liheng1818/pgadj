-- Variable-length paths may be shortened only for distinct non-source endpoints.
SAVEPOINT endpoints;
SELECT pg_temp.expect(count(*)=1, 'create second layer') FROM pgadj.cypher('demo',
  $$MATCH (b:Person {id:102}) CREATE (c:Person {id:103}) CREATE (b)-[:KNOWS]->(c) RETURN c.id$$)
  AS t(id bigint);
SELECT pg_temp.expect(count(*)=1,'cycle, self-loop and parallel edge') FROM pgadj.cypher('demo',
  $$MATCH (a:Person {id:101}),(b:Person {id:102}),(c:Person {id:103})
    CREATE (a)-[:KNOWS]->(b) CREATE (c)-[:KNOWS]->(a) CREATE (a)-[:KNOWS]->(a) RETURN a.id$$)
  AS t(id bigint);
SELECT pg_temp.expect(count(*)=1,'preserve first binding across consecutive CREATE')
FROM knows WHERE src=(SELECT vid FROM person WHERE id=103) AND dst=1;
SELECT pg_temp.expect(count(*)=1 AND bool_and(hit AND NOT miss),'bound EXISTS with local WHERE')
FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101}),(b:Person {id:102})
  RETURN EXISTS { MATCH (a)-[:KNOWS]->(b) }, EXISTS { MATCH (a)-[:KNOWS]->(x) WHERE x.id=103 }$$)
  AS r(hit boolean,miss boolean);
DO $test$
DECLARE
  q text;
  step text;
  optimized bigint[];
  reference bigint[];
  plan json;
BEGIN
  FOREACH step IN ARRAY ARRAY['-[:KNOWS*1..1]->','-[:KNOWS*1..5]->','-[:KNOWS*1..8]-','<-[:KNOWS*1..4]-'] LOOP
    q:=format('SELECT array_agg(id ORDER BY id) FROM pgadj.cypher(''demo'',
      $cy$MATCH (s:Person {id:101})%s(t) WHERE t<>s WITH DISTINCT t RETURN t.id$cy$) AS t(id bigint)',step);
    SET LOCAL pgadj.enable_reach_sets=on;
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON) '||q INTO plan;
    PERFORM pg_temp.expect(plan::text LIKE '%DistinctEndpointBFS%',step);
    EXECUTE q INTO optimized;
    SET LOCAL pgadj.enable_reach_sets=off;
    EXECUTE q INTO reference;
    PERFORM pg_temp.expect(optimized=reference AND cardinality(optimized)=
      CASE WHEN step='-[:KNOWS*1..1]->' THEN 1 ELSE 2 END,'BFS vs trail');
  END LOOP;
  SET LOCAL pgadj.enable_reach_sets=on;
  FOREACH step IN ARRAY ARRAY[
    'MATCH (s:Person {id:101})-[:KNOWS*2..3]->(t) WHERE t<>s WITH DISTINCT t RETURN count(*)',
    'MATCH (s:Person {id:101})-[:KNOWS*1..3]->(t) WITH DISTINCT t RETURN count(*)',
    'MATCH (s:Person {id:101})-[:KNOWS*1..3]->(t) WHERE t<>s RETURN count(*)'
  ] LOOP
    EXECUTE format('EXPLAIN (ANALYZE,FORMAT JSON) SELECT * FROM pgadj.cypher(''demo'',%L) AS r(n bigint)',step) INTO plan;
    PERFORM pg_temp.expect(plan::text NOT LIKE '%DistinctEndpointBFS%',step);
  END LOOP;
END $test$;
SELECT pg_temp.expect(min(n)=3,'a cycle can reach the seed')
FROM pgadj.cypher('demo',$$MATCH (s:Person {id:101})-[:KNOWS*1..3]->(t)
WITH DISTINCT t RETURN count(*)$$) AS r(n bigint);
ROLLBACK TO endpoints;
\echo PASS G distinct endpoint BFS, incoming/outgoing/both, parallel arcs, cycle and fallback
