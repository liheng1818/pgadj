SAVEPOINT props;
SELECT pg_temp.expect(count(*)=1 AND bool_and(((n).properties @> '{"score":3.25,"alias":"C","flags":[1,2]}') IS TRUE),'new vertex')
FROM pgadj.cypher('demo',$$CREATE (n:Person {id:103,score:3.25,alias:'C',flags:[1,2]}) RETURN n$$)
 AS t(n pgadj.vertex);
SELECT pg_temp.expect(count(*)=1 AND bool_and(((r).properties='{"source":"入口","weight":0.75,"ok":true,"since":2001}') IS TRUE),'new edge')
FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101}),(b:Person {alias:'C'})
  CREATE (a)-[r:KNOWS {since:2001,source:$s,weight:0.75,ok:true}]->(b) RETURN r$$,
  '{"s":"入口"}') AS t(r pgadj.relationship);
SELECT pg_temp.expect(count(*)=1 AND min(w)=0.75,'edge map filter')
FROM pgadj.cypher('demo',$$MATCH (a:Person)-[e:KNOWS {ok:true}]->(b) RETURN e.weight$$) AS t(w float8);
SELECT pg_temp.expect(count(*)=1 AND bool_and(((r).properties='{"weight":2.5,"ok":true,"note":{"city":"天津"},"since":2002}') IS TRUE),
                      'map patch and explicit removal')
FROM pgadj.cypher('demo',$$MATCH (a:Person {id:101})-[r:KNOWS]->(n:Person {id:103})
    SET r += $patch, r.since=2002 REMOVE r.source RETURN r$$,
    '{"patch":{"weight":2.5,"note":{"city":"天津"}}}') AS t(r pgadj.relationship);
SELECT pg_temp.expect(count(*)=1 AND max(w)=2.5 AND max(city)='天津','reverse heap read')
FROM pgadj.cypher('demo',$$MATCH (p:Person {id:103})<-[r:KNOWS]-(a) RETURN r.weight,r.note.city$$)
 AS t(w float8,city text);
SELECT pg_temp.expect(count(*)=1 AND bool_and((props='{"id":103,"score":3.25,"flags":[1,2],"ok":true}') IS TRUE), 'remove vertex key')
FROM pgadj.cypher('demo',$$MATCH (n:Person {id:103}) SET n += {alias:null,ok:true} RETURN properties(n)$$)
 AS t(props jsonb);
SELECT pg_temp.expect((SELECT pgadj_props='{"flags":[1,2],"ok":true}' FROM person WHERE id=103)
 AND (SELECT since=2002 AND pgadj_props->>'weight'='2.5' FROM knows WHERE dst=(SELECT vid FROM person WHERE id=103)),'Heap is authoritative');
ROLLBACK TO props;
SELECT pg_temp.expect(count(*)=2,'property transaction rollback') FROM person;
\echo PASS E mapped and dynamic properties, insert, filter, patch, reverse read, removal and rollback
