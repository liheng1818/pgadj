SAVEPOINT reverse_membership;
DO $test$
DECLARE
  sql text:=$q$SELECT * FROM pgadj.cypher('demo',
    $$MATCH (s:Person)-[:KNOWS*0..]->(t:Person)
      WHERE s.name = 'None' OR t.name = 'Bob'
      WITH collect(s.id) AS bag MATCH (n:Person) WHERE n.id IN bag RETURN count(n)$$) AS t(n bigint)$q$;
  plan json;
  n bigint;
BEGIN
  EXECUTE sql INTO n;
  EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||sql INTO plan;
  PERFORM pg_temp.expect(n=2 AND plan::text LIKE '%ReverseMembership%','including zero length');
  EXECUTE replace(sql,'Bob','Alice') INTO n;
  PERFORM pg_temp.expect(n=1,'direction');
  EXECUTE replace(replace(sql,'None','Bob'),'t.name = ''Bob''','t.name = ''None''') INTO n;
  PERFORM pg_temp.expect(n=1,'source only with witness');
  EXECUTE replace(sql,' OR ',' AND ') INTO n;
  PERFORM pg_temp.expect(n=0,'conjunction stays forward');
  SET LOCAL pgadj.enable_reverse_membership=off;
  EXECUTE sql INTO n;
  PERFORM pg_temp.expect(n=2,'forward set');
END $test$;
ROLLBACK TO reverse_membership;
\echo PASS I3 inverse membership, zero hop, direction and disjunction
