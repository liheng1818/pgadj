SAVEPOINT deletion;
SELECT * FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101}),(b:Person {id:102})
 CREATE (a)-[:KNOWS]->(a),(b)-[:KNOWS]->(a)$$) AS t(n bigint);
SELECT pg_temp.expect(n=3,'loop and parallel logical inputs') FROM pgadj.cypher('demo',
 $$MATCH (a:Person {id:101})-[:KNOWS]-(b) DETACH DELETE a RETURN count(*)$$) AS t(n bigint);
SELECT pg_temp.expect((SELECT count(*) FROM person)=1 AND (SELECT count(*) FROM knows)=0,
                      'no dangling incidences');
ROLLBACK TO deletion;
SELECT pg_temp.expect((SELECT count(*) FROM knows)=1,'restore cascade');
\echo PASS J2 streamed detach, loops, parallel relationships and rollback
