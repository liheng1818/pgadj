-- Same write shape as a CREATE with a moderator and two tag links.
SAVEPOINT write_shape;
DO $test$
DECLARE
  p json;
BEGIN
  EXECUTE $q$EXPLAIN (ANALYZE,BUFFERS,WAL,TIMING OFF,FORMAT JSON)
    SELECT * FROM pgadj.cypher('demo',
      $$MATCH (a:Person {id:101})
        CREATE (f:Person {id:105,name:'New'})-[:KNOWS]->(a)
        WITH f UNWIND [101,102] AS k
        MATCH (b:Person {id:k}) CREATE (f)-[:KNOWS]->(b)$$) AS t(n bigint)$q$ INTO p;
  PERFORM pg_temp.expect((p#>>'{0,Plan,Actual Rows}')::numeric=0 AND
    (p#>>'{0,Plan,Heap write batches}')::int>0 AND
    (p#>>'{0,Plan,WAL Records}')::int>0,'write profiles reflect real work');
END $test$;
SELECT pg_temp.expect(count(*)=3,'one vertex and three edges') FROM knows e
 JOIN person v ON v.vid=e.src WHERE v.id=105;
ROLLBACK TO write_shape;
SELECT pg_temp.expect(count(*)=0,'profile rollback') FROM person WHERE id=105;
\echo PASS I6 CREATE, WITH and UNWIND write profile, physical effects and rollback
