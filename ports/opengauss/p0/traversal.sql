-- A statement-scoped, value-per-call iterator. The explicit limit is
-- pushed into traversal even if the SQL executor buffers an SRF result.
CREATE FUNCTION pgadj_p0.expand(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS SETOF bigint[] AS '$libdir/pgadj_p0','p2_neighbors'
LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.neighbors(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                   bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS TABLE(neighbor bigint,eid bigint,rel_type integer,direction integer)
AS 'SELECT v[1],v[2],v[3]::integer,v[4]::integer FROM pgadj_p0.expand($1,$2,$3,$4,$5) AS f(v)'
LANGUAGE SQL STABLE STRICT;
CREATE FUNCTION pgadj_p0.scan_profile(bigint, integer DEFAULT -1, integer DEFAULT 0,
                                      bigint DEFAULT 0, bigint DEFAULT -1)
RETURNS bigint[] AS '$libdir/pgadj_p0','p2_profile' LANGUAGE C STABLE STRICT NOT FENCED;
