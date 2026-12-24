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
