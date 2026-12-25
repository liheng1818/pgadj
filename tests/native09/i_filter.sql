SAVEPOINT traversal_filters;
DO $test$
DECLARE
  sql text:=$q$SELECT * FROM pgadj.cypher('demo',
    $$MATCH (a:Person {id:101})-[e:KNOWS]->(b:Person)
      WHERE e.since < 2019 RETURN count(*)$$) AS t(n bigint)$q$;
  plan json;
  n bigint;
BEGIN
  EXECUTE sql INTO n;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO plan;
  PERFORM pg_temp.expect(n=0 AND (plan#>>'{0,Plan,Edge filter rejects}')::int=1,'reject before vertex lookup');
  EXECUTE replace(sql,'e.since < 2019','2020 <= e.since') INTO n;
  PERFORM pg_temp.expect(n=1,'reversed edge comparison');
  EXECUTE replace(sql,'2019','2019 OR b.id=102') INTO n;
  PERFORM pg_temp.expect(n=1,'no unsafe disjunction pushdown');
  sql:=$q$SELECT * FROM pgadj.cypher('demo',
    $$UNWIND range(1,80) AS i MATCH (a:Person {id:101})-[:KNOWS]->(b:Person {name:'Bob'})
      RETURN count(b)$$) AS t(n bigint)$q$;
  EXECUTE sql INTO n;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO plan;
  PERFORM pg_temp.expect(n=80 AND (plan#>>'{0,Plan,Vertex binding hits}')::int>0,'constant predicate cache');
  EXECUTE replace(sql,'name:''Bob''','id:i+62') INTO n;
  PERFORM pg_temp.expect(n=1,'binding dependent predicate');
  SET LOCAL pgadj.enable_traversal_filters=off;
  EXECUTE sql INTO n;
  PERFORM pg_temp.expect(n=80,'reference binding');
END $test$;
ROLLBACK TO traversal_filters;
\echo PASS I2 edge comparison, disjunction, constant and row-dependent restrictions
