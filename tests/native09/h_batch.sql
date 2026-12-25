-- A real Dense source, a second hop, parallel edges and a self-loop.
SAVEPOINT fragments;
CREATE TABLE hubs(vid bigint PRIMARY KEY,label_id int NOT NULL,id bigint,UNIQUE(id,label_id));
CREATE TABLE links(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,
                   type_id int NOT NULL,since bigint);
INSERT INTO hubs SELECT i,1,i FROM generate_series(1,1202) i;
INSERT INTO hubs VALUES(1203,2,1);
INSERT INTO links SELECT i,1,i,1,i FROM generate_series(1,1201) i;
INSERT INTO links VALUES (1202,1,2,1,1),(1203,2,1202,1,1),(1204,1202,1,1,1);
-- The second source also reaches vertex 2, and reaches the first source.
INSERT INTO links VALUES (1205,1203,2,1,1),(1206,1203,1,1,1);
SELECT pgadj._build('fan','hubs'::regclass,'links'::regclass,NULL,'C32',1,'since',NULL,'{}',32768);
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
  VALUES ('fan','Site','{1}','id','{id}','{id}'),
         ('fan','Other','{2}','id','{id}','{id}'),
         ('fan','AnySite','{1,2}','id','{id}','{id}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
  VALUES ('fan','LINK',1,'AnySite','Site','since','since');
DO $test$
DECLARE
    q text;
    plan json;
    batch bigint[];
    scalar bigint[];
BEGIN
    q:=$q$SELECT array_agg(id ORDER BY id) FROM pgadj.cypher('fan',
        $$MATCH (a:Site {id:1})-[:LINK*1..2]->(b) WHERE b<>a
        WITH DISTINCT b RETURN b.id$$) AS r(id bigint)$q$;
    SET LOCAL pgadj.enable_vm=off;
    SET LOCAL pgadj.enable_endpoint_batches=on;
    EXECUTE q INTO batch;
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON) '||q INTO plan;
    PERFORM pg_temp.expect(jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Adjacency batches" > 1 && @."Edge heap" > 1200)'),'batches check visibility');
    PERFORM pg_temp.expect(jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Bitmap ordered frontiers" == 1 && @."Route keys" == 1200 && @."Route blocks" < 20)'),
        'wide layer uses a single decode per NODE page');
    SET LOCAL pgadj.enable_sorted_routes=off;
    EXECUTE q INTO scalar;
    PERFORM pg_temp.expect(batch=scalar,'sorted page groups vs independent lookups');
    SET LOCAL pgadj.enable_sorted_routes=on;
    SET LOCAL pgadj.enable_endpoint_batches=off;
    EXECUTE q INTO scalar;
    PERFORM pg_temp.expect(batch=scalar AND cardinality(batch)=1201
       AND batch[1]=2 AND batch[1201]=1202,'Dense and sparse batches match scalar');
    SET LOCAL pgadj.enable_endpoint_batches=on;
    -- The same graph exercises compact membership and promotion.
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON) '||q INTO plan;
    PERFORM pg_temp.expect(jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Peak visited set bytes" == 4097)'), 'promotion to full bitmap');
    q:=replace(q,'id:1','id:2');
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON) '||q INTO plan;
    EXECUTE q INTO scalar;
    PERFORM pg_temp.expect(jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Peak visited set bytes" == 2048)') AND scalar=ARRAY[1,1202]::bigint[],
        'short traversal uses compact set');
    q:=replace(q,'id:2','id:1');
    SET LOCAL work_mem='64kB';
    EXECUTE 'EXPLAIN (ANALYZE,FORMAT JSON) '||q INTO plan;
    PERFORM pg_temp.expect(plan::text NOT LIKE '%DistinctEndpointBFS%', 'budget fallback');
    EXECUTE q INTO scalar;
    PERFORM pg_temp.expect(batch=scalar,'fallback retains results');
END $test$;
SELECT pg_temp.expect(n=2,'composite label retains both seeds with same business ID')
FROM pgadj.cypher('fan',$$MATCH (s:AnySite {id:1}) RETURN count(s)$$) AS t(n bigint);
SELECT pg_temp.expect(n=1,'single label shares only one seed')
FROM pgadj.cypher('fan',$$MATCH (s:Other {id:1}) RETURN count(s)$$) AS t(n bigint);
SELECT pg_temp.expect(n=1201,'shared endpoints counted once, source excluded per expansion')
FROM pgadj.cypher('fan',$$MATCH (a:AnySite {id:1})-[:LINK*1..1]->(b) WHERE a<>b
  RETURN count(DISTINCT b)$$) AS t(n bigint);
SELECT pg_temp.expect(n=1201 AND total=721801,'global dedup before property aggregation')
FROM pgadj.cypher('fan',$$MATCH (a:AnySite {id:1})-[:LINK*1..1]->(b) WHERE a<>b
  WITH DISTINCT b AS v RETURN count(*),sum(v.id)$$) AS t(n bigint,total bigint);
ROLLBACK TO fragments;
\echo PASS H6 single and composite labels over colliding business keys
\echo PASS H1 batched Dense and sparse endpoints, visibility and budget fallback
\echo PASS H3 compact membership and bitmap promotion
\echo PASS H4 sorted route batches with bounded memory
