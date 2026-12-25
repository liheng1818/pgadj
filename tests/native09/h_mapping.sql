SAVEPOINT mapping;
SET LOCAL pgadj.enable_plan_cache=on;
DO $test$
DECLARE
    q text:=$q$SELECT * FROM pgadj.cypher('demo',
      $$MATCH (a:Person {id:101})-[:KNOWS*1..2]->(b) WHERE b<>a
        WITH DISTINCT b RETURN count(*)$$) AS t(n bigint)$q$;
    p json;
    n bigint;
BEGIN
    EXECUTE q INTO n;
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||q INTO p;
    PERFORM pg_temp.expect(n=1 AND (p#>>'{0,Plan,Mapping decode hits}')::int=1, 'validated mapping reuse');
    DELETE FROM pgadj.edge_model WHERE graph_name='demo' AND label='KNOWS';
    INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
      VALUES ('demo','KNOWS',2,'Person','Person','since','since');
    EXECUTE q INTO n;
    PERFORM pg_temp.expect(n=0, 'replacement of model with same number of rows');
    SET LOCAL pgadj.enable_plan_cache=off;
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||q INTO p;
    PERFORM pg_temp.expect((p#>>'{0,Plan,Mapping decode hits}')::int=0, 'cache disabled');
END $test$;
ROLLBACK TO mapping;
SELECT pg_temp.expect(n=1,'rolled-back model is not reused')
FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101})-[:KNOWS*1..2]->(b) WHERE b<>a
  WITH DISTINCT b RETURN count(*)$$) AS t(n bigint);
\echo PASS H7 mapping snapshot validation, replacement and rollback
