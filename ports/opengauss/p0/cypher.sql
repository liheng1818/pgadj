CREATE SCHEMA pgadj;
REVOKE ALL ON SCHEMA pgadj FROM PUBLIC;
CREATE FUNCTION pgadj.cypher(graph_name text, query_text text, parameters jsonb DEFAULT '{}'::jsonb)
RETURNS SETOF record AS '$libdir/pgadj_p0','p3_cypher'
LANGUAGE C VOLATILE STRICT NOT FENCED
SET search_path = pg_catalog, pgadj_p0;
REVOKE EXECUTE ON FUNCTION pgadj.cypher(text,text,jsonb) FROM PUBLIC;
