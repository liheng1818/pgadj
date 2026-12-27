-- P4-0 only. Run with ON_ERROR_STOP in a NEW private database. Never
-- migrate a live graph or switch the interpretation of existing arcs.
\ir install.sql
BEGIN;
LOCK TABLE pgadj_p0.person, pgadj_p0.edge, pgadj_p0.x1, pgadj_p0.xd,
           pgadj_p0.dense IN ACCESS EXCLUSIVE MODE;
DO $empty$
BEGIN
    IF EXISTS (SELECT 1 FROM pgadj_p0.person) OR EXISTS (SELECT 1 FROM pgadj_p0.edge)
        OR EXISTS (SELECT 1 FROM pgadj_p0.x1) OR EXISTS (SELECT 1 FROM pgadj_p0.xd)
        OR EXISTS (SELECT 1 FROM pgadj_p0.dense) THEN
        RAISE EXCEPTION 'EdgeRef requires a fresh install';
    END IF;
END;
$empty$;
DROP FUNCTION pgadj_p0.add_edge(bigint,bigint,bigint,integer);
DROP FUNCTION pgadj_p0.delete_edge(bigint,bigint,bigint);
DROP SEQUENCE pgadj_p0.cypher_eid;
DROP TABLE pgadj_p0.edge;
CREATE TABLE pgadj_p0.edge (
    src bigint NOT NULL, dst bigint NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535), ts bigint
) WITH (storage_type=ustore);
CREATE FUNCTION pgadj_p0.edge_ref(tid) RETURNS bigint
AS '$libdir/pgadj_p0','p4_edge_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.edge_tid(bigint) RETURNS tid
AS '$libdir/pgadj_p0','p4_edge_tid' LANGUAGE C IMMUTABLE STRICT NOT FENCED;

CREATE OR REPLACE FUNCTION pgadj_p0.edge_type_at(edge_key bigint, s bigint, d bigint)
RETURNS integer AS 'SELECT rel_type FROM pgadj_p0.edge
    WHERE ctid=pgadj_p0.edge_tid($1) AND src=$2 AND dst=$3'
LANGUAGE SQL STABLE STRICT;

CREATE OR REPLACE FUNCTION pgadj_p0.detach_rows(x bigint, incident bigint[])
RETURNS TABLE(edge_key bigint,source_ref bigint,target_ref bigint,typ integer)
AS $rows$
DECLARE
    tids tid[];
BEGIN
    SELECT array_agg(pgadj_p0.edge_tid(v)) INTO tids FROM unnest(incident) v;
    RETURN QUERY DELETE FROM pgadj_p0.edge
        WHERE ctid=ANY(tids) AND (src=x OR dst=x)
        RETURNING pgadj_p0.edge_ref(ctid),src,dst,rel_type;
END;
$rows$ LANGUAGE plpgsql VOLATILE STRICT;

-- Caller holds both lifetime locks and the exclusive directed pair lock
-- from before the match, and has the UPDATE RETURNING result. No stale
-- edge handle is accepted from the application. A move can change the
-- shard and tree key. Serialize this rare path on the two owners only.
CREATE FUNCTION pgadj_p0.retarget(s bigint,d bigint,typ integer,prev bigint,nxt bigint)
RETURNS void AS $move$
BEGIN
    IF prev=nxt THEN RETURN; END IF;
    PERFORM pgadj_p0.lock_ref(least(s,d),false);
    IF s<>d THEN PERFORM pgadj_p0.lock_ref(greatest(s,d),false); END IF;
    PERFORM pgadj_p0.edit_side(s,d,prev,typ,true,true);
    IF s<>d THEN PERFORM pgadj_p0.edit_side(d,s,-prev,typ,true,true); END IF;
    PERFORM pgadj_p0.edit_side(s,d,nxt,typ,false,true);
    IF s<>d THEN PERFORM pgadj_p0.edit_side(d,s,-nxt,typ,false,true); END IF;
END;
$move$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE OR REPLACE FUNCTION pgadj.cypher(graph_name text, query_text text, parameters jsonb DEFAULT '{}'::jsonb)
RETURNS SETOF record AS '$libdir/pgadj_p0','p4_cypher'
LANGUAGE C VOLATILE STRICT NOT FENCED
SET search_path = pg_catalog, pgadj_p0;

REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON FUNCTION pgadj.cypher(text,text,jsonb) FROM PUBLIC;
COMMIT;
