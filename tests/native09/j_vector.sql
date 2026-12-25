SAVEPOINT vectors;
DO $test$
DECLARE p json;
BEGIN
    EXECUTE $q$EXPLAIN (ANALYZE,WAL,TIMING OFF,FORMAT JSON)
      SELECT * FROM pgadj.cypher('demo',
      $$UNWIND $rows AS r MATCH (p:Person {id:r.id}) SET p.name=r.n RETURN p.name$$,
      '{"rows":[{"id":102,"n":null},{"id":101,"n":"张三"}]}') AS t(n text)$q$ INTO p;
    PERFORM pg_temp.expect((p#>>'{0,Plan,Vector assignments}')::int=2 AND
      (p#>>'{0,Plan,Locked write targets}')::int=2 AND
      (p#>>'{0,Plan,Heap write batches}')::int=1 AND
      (p#>>'{0,Plan,Heap and indexes WAL bytes}')::int>0,'one vector batch');
END $test$;
SELECT pg_temp.expect(array_agg(name ORDER BY vid)=ARRAY['张三',NULL],'key/value alignment') FROM person;
SELECT pg_temp.expect(count(*)=3,'repeated keys keep logical rows')
FROM pgadj.cypher('demo',$$UNWIND $rows AS r MATCH (p:Person {id:r.id})
SET p.name=r.n RETURN p.name$$,
'{"rows":[{"id":102,"n":"first"},{"id":101,"n":"second"},{"id":102,"n":"last"}]}') AS t(n text);
SELECT pg_temp.expect(name='last','duplicate key order') FROM person WHERE id=102;
ROLLBACK TO vectors;
SELECT pg_temp.expect(name='Alice','vector rollback') FROM person WHERE id=101;
\echo PASS J1 heterogeneous assignments, NULL, duplicates, instrumentation, rollback
