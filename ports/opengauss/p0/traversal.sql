-- A statement-scoped, value-per-call iterator. The explicit limit is
-- pushed into traversal even if the SQL executor buffers an SRF result.
CREATE FUNCTION pgadj_p0.expand(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS SETOF bigint[] AS '$libdir/pgadj_p0','p2_neighbors'
LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.neighbors(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                   bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS TABLE(neighbor bigint,edge_ref bigint,rel_type integer,direction integer)
AS '$libdir/pgadj_p0','p13_neighbors' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.scan_profile(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                      bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS bigint[] AS '$libdir/pgadj_p0','p2_profile' LANGUAGE C STABLE STRICT NOT FENCED;
