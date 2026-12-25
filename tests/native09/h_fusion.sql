SAVEPOINT fusion;
DO $test$
DECLARE
    q text;
    plan json;
    got bigint;
BEGIN
    q:=$q$SELECT * FROM pgadj.cypher('demo',
        $$MATCH (s:Person {id:101})-[:KNOWS*1..6]-(x) WHERE s<>x
          WITH DISTINCT x AS v RETURN count(*)$$) AS t(n bigint)$q$;
    FOR i IN 0..3 LOOP
        PERFORM set_config('pgadj.enable_endpoint_batches',((i&1)=1)::text,true);
        PERFORM set_config('pgadj.enable_distinct_fusion',((i&2)=2)::text,true);
        EXECUTE q INTO got;
        EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||q INTO plan;
        PERFORM pg_temp.expect(got=1 AND
            (plan::text LIKE '%UniqueCardinality%')=((i&2)=2) AND
            ((plan#>>'{0,Plan,Adjacency batches}')::int>0)=((i&1)=1)
            AND (plan#>>'{0,Plan,Rows materialized}')::int=CASE WHEN i>=2 THEN 1 ELSE 2 END,
            'independent selection of batch and aggregate');
    END LOOP;
    EXECUTE replace(q,'id:101','id:999') INTO got;
    PERFORM pg_temp.expect(got=0,'global aggregate over empty input');
    EXECUTE replace(q,'DISTINCT x AS v','DISTINCT x AS v LIMIT 0') INTO got;
    PERFORM pg_temp.expect(got=0,'LIMIT barrier');
    EXECUTE replace(q,'(x) WHERE','(x:Person) WHERE') INTO got;
    PERFORM pg_temp.expect(got=1,'endpoint label filter');
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON)'||replace(q,'(x) WHERE','(x:Person) WHERE') INTO plan;
    PERFORM pg_temp.expect(plan::text NOT LIKE '%UniqueCardinality%' AND
       (plan#>>'{0,Plan,Distinct rows streamed}')::int=1,'filtered endpoints stream');
END $test$;

SELECT pg_temp.expect(a=1 AND b=1 AND c=1,'count variants share unique set')
FROM pgadj.cypher('demo',$$MATCH (s:Person {id:101})-[:KNOWS*1..3]-(x) WHERE s<>x
  WITH DISTINCT x AS v RETURN count(*),count(v),count(DISTINCT v)$$) AS t(a bigint,b bigint,c bigint);
SELECT pg_temp.expect(a=4 AND b=3 AND c=6 AND d=1 AND e=3,'nulls and repeated values')
FROM pgadj.cypher('demo',$$UNWIND [1,2,2,null,3,null] AS x WITH DISTINCT x
  RETURN count(*),count(x),sum(x),min(x),max(x)$$) AS t(a bigint,b bigint,c bigint,d bigint,e bigint);
SELECT pg_temp.expect(array_agg(k ORDER BY k)=ARRAY[1,2]::bigint[] AND sum(n)=4,'two keys and grouped aggregation')
FROM pgadj.cypher('demo',$$UNWIND [1,2,1] AS x UNWIND [1,2] AS y WITH DISTINCT x,y
  RETURN x AS k,count(y) AS n ORDER BY k$$) AS t(k bigint,n bigint);
SELECT pg_temp.expect(n=2 AND s=203,'distinct properties aggregate')
FROM pgadj.cypher('demo',$$MATCH (p:Person) WITH DISTINCT p RETURN count(p),sum(p.id)$$)
    AS t(n bigint,s bigint);
ROLLBACK TO fusion;
\echo PASS H2 unique cardinality, grouped streaming, aliases, NULL, barriers and empty sets
