CREATE TABLE pgadj.cypher_schema (
 graph_id bigint PRIMARY KEY REFERENCES pgadj.registry(graph_id) ON DELETE CASCADE,
 generation bigint NOT NULL,
 revision bigint NOT NULL GENERATED ALWAYS AS IDENTITY,
 binding jsonb NOT NULL
);
REVOKE ALL ON pgadj.cypher_schema FROM PUBLIC;
CREATE FUNCTION pgadj.shortest_distance(g text, source bigint, target bigint,
    direction text, kind int, max_depth int DEFAULT -1)
RETURNS int AS 'MODULE_PATHNAME','pgadj_shortest_distance' LANGUAGE C VOLATILE STRICT;

-- Registry ids are resolved by the server, never extracted from Cypher text.
CREATE FUNCTION pgadj._bind_native(query text, catalog jsonb, params jsonb, wire boolean)
RETURNS text AS 'MODULE_PATHNAME','pgadj_cypher_bind_native'
LANGUAGE C STRICT STABLE PARALLEL RESTRICTED;
CREATE FUNCTION pgadj._bound_program(g text, query text, params jsonb, wire boolean)
RETURNS TABLE(program text, binding jsonb, revision bigint) LANGUAGE SQL STABLE STRICT
SET search_path=pg_catalog,pg_temp AS $$
 SELECT pgadj._bind_native($2,s.binding || jsonb_build_object(
     'v',r.v::bigint,'e',r.e::bigint,'cover',r.cover,'include',r.node_include,
     'vertex_attr',r.vertex_attr,'graph',r.graph_id,'generation',r.generation,
     'revision',s.revision),$3,$4),s.binding,s.revision
 FROM pgadj.registry r JOIN pgadj.cypher_schema s USING(graph_id,generation)
 WHERE r.name=$1 AND r.layout>0
$$;
CREATE FUNCTION pgadj.cypher_bound(g text, query text, params jsonb DEFAULT '{}'::jsonb)
RETURNS jsonb LANGUAGE plpgsql STABLE STRICT SET search_path=pg_catalog,pg_temp AS $$
DECLARE result jsonb;
BEGIN
 SELECT program::jsonb INTO result FROM pgadj._bound_program(g,query,params,false);
 IF NOT FOUND THEN RAISE EXCEPTION 'missing graph binding' USING ERRCODE='22023'; END IF;
 RETURN result;
END $$;
REVOKE ALL ON FUNCTION pgadj._bind_native(text,jsonb,jsonb,boolean),
 pgadj._bound_program(text,text,jsonb,boolean),pgadj.cypher_bound(text,text,jsonb) FROM PUBLIC;
