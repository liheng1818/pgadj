SAVEPOINT late_properties;
DO $test$
DECLARE
  sql text:=$q$SELECT * FROM pgadj.cypher('demo',
    $$MATCH (a:Person) RETURN a.id AS id,a.name AS who
    ORDER BY id DESC SKIP 1 LIMIT 1$$) AS t(id bigint,who text)$q$;
  plan json;
  rec record;
BEGIN
  EXECUTE sql INTO rec;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO plan;
  PERFORM pg_temp.expect(rec.id=101 AND rec.who='Alice' AND
    (plan#>>'{0,Plan,TopK properties deferred}')::int=2 AND
    (plan#>>'{0,Plan,TopK properties resolved}')::int=1,'resolve after skip');
  EXECUTE replace(sql,'id DESC','who ASC') INTO rec;
  PERFORM pg_temp.expect(rec.id=102 AND rec.who='Bob','do not defer the sort alias');
  SET LOCAL pgadj.enable_late_topk=off;
  EXECUTE sql INTO rec;
  PERFORM pg_temp.expect(rec.who='Alice','eager property result');
END $test$;
ROLLBACK TO late_properties;
\echo PASS I4 late projection, alias ordering and SKIP
