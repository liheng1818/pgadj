-- Optional single-node experiment. Apply after install_edgeref.sql with the
-- install-plan build in a private database. Opt in once per backend.
CREATE OR REPLACE FUNCTION pgadj_p0.enable_graph_expand() RETURNS boolean
AS '$libdir/pgadj_p0','p1_enable_graph_expand' LANGUAGE C VOLATILE NOT FENCED;
REVOKE ALL ON FUNCTION pgadj_p0.enable_graph_expand() FROM PUBLIC;

-- Explicit marker with a native SRF fallback if the hook is absent.
-- neighbors() stays available as an independent FunctionScan control.
CREATE OR REPLACE FUNCTION pgadj_p0.graph_expand(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                                 bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS TABLE(neighbor bigint, edge_ref bigint, rel_type integer, direction integer)
AS '$libdir/pgadj_p0','p13_neighbors' LANGUAGE C STABLE STRICT NOT FENCED;
REVOKE ALL ON FUNCTION pgadj_p0.graph_expand(bigint,integer,integer,bigint,bigint) FROM PUBLIC;
