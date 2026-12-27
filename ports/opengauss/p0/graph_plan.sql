-- Optional single-node experiment. Apply after install_edgeref.sql with the
-- install-plan build in a private database. Opt in once per backend.
CREATE OR REPLACE FUNCTION pgadj_p0.enable_graph_expand() RETURNS boolean
AS '$libdir/pgadj_p0','p1_enable_graph_expand' LANGUAGE C VOLATILE NOT FENCED;
REVOKE ALL ON FUNCTION pgadj_p0.enable_graph_expand() FROM PUBLIC;
