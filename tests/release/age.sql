-- Optional comparison only. Run with psql -X in a separate, fresh AGE database.
\set ON_ERROR_STOP on
BEGIN;
CREATE EXTENSION age;
LOAD 'age';
SET LOCAL search_path = ag_catalog, "$user", public;
SELECT create_graph('demo');
SELECT * FROM cypher('demo', $$
  CREATE (:Person {id:101,name:'Alice'})-[:KNOWS]->(:Person {id:102,name:'Bob'})
$$) AS t(v agtype);

PREPARE friends(agtype) AS
SELECT * FROM cypher(
  'demo', $$MATCH (p:Person {id:$id})-[:KNOWS]->(f:Person) RETURN f.name$$, $1
) AS t(name agtype);
EXECUTE friends('{"id":101}') \gset before_
SAVEPOINT change;
PREPARE rename_person(agtype) AS
SELECT * FROM cypher(
  'demo', $$MATCH (p:Person {id:$id}) SET p.name=$name RETURN p.name$$, $1
) AS t(name agtype);
EXECUTE rename_person('{"id":102,"name":"Chen"}') \gset updated_
EXECUTE friends('{"id":101}') \gset after_
ROLLBACK TO change;
EXECUTE friends('{"id":101}') \gset restored_
SELECT * FROM cypher('demo', $$MATCH (p:Person {id:102}) SET p.name='Dana'$$) AS t(v agtype);
\set silent_rows :ROW_COUNT
EXECUTE friends('{"id":101}') \gset silent_
SELECT array_agg(id::text ORDER BY id::text) AS ids
FROM cypher('demo', $$MATCH (p:Person) SET p.name='A' RETURN p.id ORDER BY p.id$$)
AS t(id agtype) \gset batch_
SELECT :'before_name'='"Bob"' AND :'updated_name'='"Chen"' AND :'after_name'='"Chen"'
   AND :'restored_name'='"Bob"' AND :silent_rows=0 AND :'silent_name'='"Dana"'
   AND :'batch_ids'::text[]=ARRAY['101','102'] AS ok
\gset
\if :ok
  \echo PASS AGE expand, parameterized writes, rollback, no RETURN and multiple results
\else
  DO $$ BEGIN RAISE EXCEPTION 'AGE Cypher result mismatch'; END $$;
\endif
DEALLOCATE friends;
DEALLOCATE rename_person;
ROLLBACK;
