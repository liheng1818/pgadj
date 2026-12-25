SELECT pg_temp.expect(count(*)=1 AND bool_and(((v).vid=1 AND (v).labels='{Person}' AND (v).properties->>'name'='Alice'
   AND (r).eid=1 AND (r).src=1 AND (r).dst=2 AND (r).type='KNOWS'
   AND (r).properties='{"since":2020}' AND cardinality((p).vertices)=2
   AND ((p).vertices[1]).vid=2 AND ((p).relationships[1]).src=1) IS TRUE),'reverse path and stored edge orientation')
FROM pgadj.cypher('demo',$$MATCH p=(b:Person {id:102})<-[r:KNOWS]-(a) RETURN a,r,p$$)
  AS t(v pgadj.vertex,r pgadj.relationship,p pgadj.path);
SELECT pg_temp.expect(count(*)=1 AND bool_and(((a[1]).vid=1 AND (a[2]).vid=2 AND k='{id,name}' AND x='{"since":2020}'
    AND ls='{Person}' AND i=1) IS TRUE),'entity arrays and scalar functions')
FROM pgadj.cypher('demo',$$MATCH p=(a:Person {id:101})-[r:KNOWS]->(b)
RETURN nodes(p),keys(a),properties(r),labels(a),id(r)$$)
  AS t(a pgadj.vertex[],k text[], x jsonb, ls text[], i bigint);
SAVEPOINT entity;
SELECT pg_temp.expect(count(*)=1 AND bool_and(((v).properties->>'name'='Chen') IS TRUE),'write must see new entity')
FROM pgadj.cypher('demo',$$MATCH (p:Person {id:102}) SET p.name='Chen' RETURN p$$)
 AS t(v pgadj.vertex);
ROLLBACK TO entity;
ALTER TYPE pgadj.vertex ALTER ATTRIBUTE vid TYPE text;
DO $test$
BEGIN
  BEGIN
    PERFORM * FROM pgadj.cypher('demo',$$MATCH (a:Person) RETURN a$$) AS t(a pgadj.vertex);
    RAISE EXCEPTION 'accepted mismatched type layout';
  EXCEPTION WHEN invalid_parameter_value THEN
    IF SQLERRM NOT LIKE '%graph type layout mismatch%' THEN RAISE; END IF;
  END;
END $test$;
ROLLBACK TO entity;
\echo PASS D vertex, relationship, path, orientation, graph functions and write RETURN
