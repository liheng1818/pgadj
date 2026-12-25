SELECT pg_temp.expect(count(*)=1 AND bool_and((i=7 AND amt=2.25 AND flag AND missing IS NULL
  AND a=ARRAY[3,4] AND x='{"a":[true,null,{"key":"中文"}]}'::jsonb) IS TRUE),
  'typed results and nested parameters')
FROM pgadj.cypher('demo', $$RETURN $i, $amount, $ok, $n, $list, $map$$,
  '{"i":7,"amount":2.25,"ok":true,"n":null,"list":[3,4],"map":{"a":[true,null,{"key":"中文"}]}}')
  AS t(i int,amt numeric,flag boolean,missing text,a int[],x jsonb);
SAVEPOINT typed;
SELECT pg_temp.expect(count(*)=2 AND max(rowdata->>'name')='Y','UNWIND typed output')
FROM pgadj.cypher('demo',$$UNWIND $rows AS r MATCH (p:Person {id:r.id})
  SET p.name=r.name RETURN {id:p.id,name:p.name}$$,
  '{"rows":[{"id":101,"name":"X"},{"id":102,"name":"Y"}]}') AS t(rowdata jsonb);
ROLLBACK TO typed;
DO $test$
BEGIN
  BEGIN
    PERFORM * FROM pgadj.cypher('demo',$$MATCH (p:Person) SET p.name='bad' RETURN 40000$$)
      AS t(n smallint);
    RAISE EXCEPTION 'expected smallint overflow';
  EXCEPTION WHEN numeric_value_out_of_range THEN NULL; END;
  PERFORM pg_temp.expect((SELECT name='Alice' FROM person WHERE id=101),'atomic conversion failure');
END $test$;
\echo PASS C typed results, nested maps, NULL, list and atomic conversion errors
