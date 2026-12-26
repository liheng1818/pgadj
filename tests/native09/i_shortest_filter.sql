-- A disallowed short path and two tied, longer valid paths. The final
-- WHERE must not discard a pair before searching the admissible subgraph.
SAVEPOINT shortest_filter;
SELECT * FROM pgadj.cypher('demo',$$
    MATCH (a:Person {id:101}),(b:Person {id:102})
    SET a.score=20,b.score=12
    CREATE (c:Person {id:103,score:24})
    CREATE (d:Person {id:104,score:21})
    CREATE (e:Person {id:105,score:22})
    CREATE (f:Person {id:106,score:23})
    CREATE (g:Person {id:107})
    CREATE (a)-[:KNOWS]->(c)
    CREATE (a)-[:KNOWS]->(d)
    CREATE (b)-[:KNOWS]->(f)
    CREATE (c)-[:KNOWS]->(e)
    CREATE (d)-[:KNOWS]->(e)
    CREATE (e)-[:KNOWS]->(f)
    CREATE (a)-[:KNOWS]->(g)
    CREATE (g)-[:KNOWS]->(f)
    RETURN f.id$$) AS t(id bigint);
DO $test$
DECLARE
    result bigint;
    mode text;
    query text:=$q$SELECT count(*) FROM pgadj.cypher('demo',
      $$MATCH (a:Person {id:101}),(b:Person {id:106}) WITH a,b
        MATCH p=shortestPath((a)-[:KNOWS*1..3]->(b))
        WHERE all(x IN nodes(p) WHERE x.score >= $minimum)
        RETURN length(p)$$,'{"minimum":18}'::jsonb) AS t(d bigint)$q$;
BEGIN
    FOREACH mode IN ARRAY ARRAY['on','off'] LOOP
        PERFORM set_config('pgadj.enable_bidirectional',mode,true);
        EXECUTE replace(query,'count(*)','max(d)') INTO result;
        PERFORM pg_temp.expect(result=3,'shorter routes have a failing or null score');
        EXECUTE replace(query,'shortestPath','allShortestPaths') INTO result;
        PERFORM pg_temp.expect(result=2,'all admissible ties');
        EXECUTE replace(query,'1..3','1..2') INTO result;
        PERFORM pg_temp.expect(result=0,'depth bound');
        EXECUTE replace(query,'id:106','id:102') INTO result;
        PERFORM pg_temp.expect(result=0,'rejected target');
        EXECUTE replace(query,'id:101','id:102') INTO result;
        PERFORM pg_temp.expect(result=0,'rejected source');
        EXECUTE replace(replace(query,'count(*)','max(d)'), 'RETURN length', 'OR true RETURN length') INTO result;
        PERFORM pg_temp.expect(result=2,'do not push disjuncts');
        EXECUTE replace(replace(query,'count(*)','max(d)'), 'WHERE all','WITH p WHERE all') INTO result;
        PERFORM pg_temp.expect(result IS NULL,'WITH remains a post-filter');
    END LOOP;
END $test$;
ROLLBACK TO shortest_filter;
