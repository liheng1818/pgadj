-- Dynamic query texts must dispatch by AST on every execution of the same generic plan.
SET LOCAL plan_cache_mode=force_generic_plan;
PREPARE native(text,jsonb) AS SELECT * FROM pgadj.cypher('demo',$1,$2) AS t(n text);
EXECUTE native('MATCH (n:Person {id:$id}) RETURN n.name','{"id":102}') \gset initial_
SAVEPOINT test_change;
EXECUTE native('MATCH (n:Person {id:$id}) SET n.name=$value RETURN n.name',
               '{"id":102,"value":"陈"}') \gset change_
EXECUTE native('MATCH (n:Person {id:$id}) RETURN n.name','{"id":102}') \gset readback_
ROLLBACK TO test_change;
EXECUTE native('MATCH (n:Person {id:$id}) RETURN n.name','{"id":102}') \gset again_
SELECT pg_temp.expect(:'initial_n'='Bob' AND :'change_n'='陈' AND :'readback_n'='陈'
                     AND :'again_n'='Bob','generic plan and rollback');
DEALLOCATE native;
SET LOCAL plan_cache_mode=auto;
SAVEPOINT batch;
SELECT pg_temp.expect(array_agg(id ORDER BY id)=ARRAY[201,202]::bigint[], 'multirow CREATE')
FROM pgadj.cypher('demo', $$UNWIND [201,202] AS k CREATE (n:Person {id:k}) RETURN n.id$$) AS t(id bigint);
SELECT pg_temp.expect(count(*)=0,'no RETURN')
FROM pgadj.cypher('demo', $$MATCH (n:Person {id:201}) DELETE n$$) AS t(result jsonb);
SELECT pg_temp.expect(count(*)=1 AND min(id)=202,'delete took effect') FROM person WHERE id>200;
SELECT pg_temp.expect(count(*)=0,'no matches')
FROM pgadj.cypher('demo', $$MATCH (p:Person {id:444}) SET p.name='x' RETURN p.name$$) AS t(n text);
ROLLBACK TO batch;
\echo PASS B unified dispatch, generic plans, multiple rows, no RETURN and rollback
