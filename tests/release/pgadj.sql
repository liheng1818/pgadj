-- Run with psql -X on a fresh PostgreSQL 18 test database as superuser.
\set ON_ERROR_STOP on
BEGIN ISOLATION LEVEL READ COMMITTED;
CREATE EXTENSION pgadj;
LOAD 'pgadj';

-- No secondary extension or PL/Python may be required by these entry points.
DO $$
BEGIN
  IF (SELECT extversion FROM pg_extension WHERE extname='pgadj') IS DISTINCT FROM '0.9.0'
     OR EXISTS (SELECT FROM pg_extension WHERE extname IN ('pgadj_cypher', 'plpython3u', 'age'))
     OR (SELECT count(*) FROM pg_proc p JOIN pg_language l ON p.prolang=l.oid
         WHERE p.pronamespace='pgadj'::regnamespace AND l.lanname='c'
         AND p.proname IN ('cypher','cypher_native','cypher_write')) <> 5 THEN
    RAISE EXCEPTION 'expected only the native pgadj entry points';
  END IF;
END $$;

CREATE TABLE person(vid bigint PRIMARY KEY, label_id int NOT NULL, id bigint UNIQUE, name text);
CREATE TABLE knows(eid bigint PRIMARY KEY, src bigint NOT NULL, dst bigint NOT NULL,
                   type_id int NOT NULL);
INSERT INTO person VALUES (1,1,101,'Alice'),(2,1,102,'Bob');
INSERT INTO knows VALUES (1,1,2,1);
SELECT pgadj.create_graph_index('demo','person','knows');
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
  VALUES ('demo','Person','{1}','id','{id,name}','{id,name}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label)
  VALUES ('demo','KNOWS',1,'Person','Person');

PREPARE friends(bigint) AS
SELECT * FROM pgadj.cypher_native(
  'demo', $$MATCH (p:Person {id:$id})-[:KNOWS]->(f:Person) RETURN f.name$$,
  ARRAY['id'], ARRAY[$1], '{}'::text[], '{}'::text[]
) AS t(name text);
EXECUTE friends(101) \gset before_
SAVEPOINT change;
PREPARE rename_person(jsonb) AS
SELECT * FROM pgadj.cypher_write(
  'demo', $$MATCH (p:Person {id:$id}) SET p.name=$name RETURN p.name$$, $1
);
EXECUTE rename_person('{"id":102,"name":"Chen"}') \gset updated_
EXECUTE friends(101) \gset after_
DO $$
DECLARE plan json;
BEGIN
  EXECUTE 'EXPLAIN (FORMAT JSON) EXECUTE friends(101)' INTO plan;
  IF plan #>> '{0,Plan,Custom Plan Provider}' IS DISTINCT FROM 'GraphExpandPipeline' THEN
    RAISE EXCEPTION 'unexpected read plan %', plan;
  END IF;
  EXECUTE 'EXPLAIN (FORMAT JSON) EXECUTE rename_person(''{}'')' INTO plan;
  IF plan #>> '{0,Plan,Custom Plan Provider}' IS DISTINCT FROM 'GraphExpandPipeline' THEN
    RAISE EXCEPTION 'unexpected write plan %', plan;
  END IF;
END $$;
ROLLBACK TO change;
EXECUTE friends(101) \gset restored_
SELECT * FROM pgadj.cypher_write('demo', $$MATCH (p:Person {id:102}) SET p.name='Dana'$$)
\gset silent_
SELECT name FROM person WHERE id=102 \gset heap_
SELECT * FROM pgadj.cypher_write('demo',
  $$MATCH (p:Person) SET p.name=$name RETURN p.id ORDER BY p.id$$,
  '{"name":"A"}'::jsonb) \gset batch_
SELECT :'before_name'='Bob' AND :'after_name'='Chen' AND :'restored_name'='Bob'
   AND :'updated_result'::jsonb='[["Chen"]]'::jsonb AND :updated_properties_set=1
   AND :'silent_result'::jsonb='[]'::jsonb AND :silent_properties_set=1
   AND :'heap_name'='Dana' AND :batch_properties_set=2
   AND :'batch_result'::jsonb='[[101],[102]]'::jsonb AS ok
\gset
\if :ok
  \echo PASS native plans, expand, parameterized writes, rollback, no RETURN and multiple results
\else
  DO $$ BEGIN RAISE EXCEPTION 'native Cypher result mismatch'; END $$;
\endif
DEALLOCATE friends;
DO $test$
BEGIN
  BEGIN
    PERFORM * FROM pgadj.cypher('demo', $$MATCH (p:Person) SET p.unknown='x'$$) AS t(result jsonb);
    RAISE EXCEPTION 'expected unmapped write rejection';
  EXCEPTION WHEN invalid_parameter_value THEN
    IF SQLERRM NOT LIKE '%unknown vertex property%' THEN RAISE; END IF;
  END;
END $test$;
DEALLOCATE rename_person;
ROLLBACK;
