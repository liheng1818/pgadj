-- EdgeRef v2 only. Run with ON_ERROR_STOP in a NEW private database. Never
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
CREATE FUNCTION pgadj_p0.edge_ref(tid,bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p4_edge_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE OR REPLACE FUNCTION pgadj_p0.bucket(bigint) RETURNS integer
AS '$libdir/pgadj_p0','p4_bucket' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE OR REPLACE FUNCTION pgadj_p0.dense_route(bigint,integer,bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p4_route' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE OR REPLACE FUNCTION pgadj_p0.route_probe(bigint,integer,bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p4_route' LANGUAGE C STABLE STRICT NOT FENCED;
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
    -- Return the original handle with its route, even after multiple moves.
    RETURN QUERY WITH removed AS (
        DELETE FROM pgadj_p0.edge WHERE ctid=ANY(tids) AND (src=x OR dst=x)
        RETURNING ctid AS old_tid,src,dst,rel_type
    )
    SELECT h,src,dst,rel_type FROM removed JOIN unnest(incident) h
        ON pgadj_p0.edge_tid(h)=old_tid;
END;
$rows$ LANGUAGE plpgsql VOLATILE STRICT;

\ir properties.sql
\ir retarget.sql

-- The lifetime and exclusive directed pair locks protect the matched rows
-- from DELETE, DETACH and other writers, even before the new TID is known.
-- No bucket changes on relocation. Use the same non-growing probe as ED.
-- Order owners first, then the union of BOTH owners' physical shard sets.
CREATE FUNCTION pgadj_p0.lock_existing(s bigint,d bigint,typ integer,handles bigint[])
RETURNS void AS $locks$
DECLARE
    a bigint := least(s,d);
    b bigint := greatest(s,d);
    l bigint;
    r bigint := 0;
    shard_ref bigint;
BEGIN
    IF handles[1] IS NULL THEN RAISE EXCEPTION 'missing matched edge'; END IF;
    l := pgadj_p0.guard_route(a,typ,handles[1],true);
    IF a<>b THEN r := pgadj_p0.guard_route(b,typ,handles[1],true); END IF;
    IF array_length(handles,1)=1 THEN
        IF least(l,r)>0 AND l<>r THEN PERFORM pgadj_p0.lock_ref(least(l,r),false); END IF;
        IF greatest(l,r)>0 THEN PERFORM pgadj_p0.lock_ref(greatest(l,r),false); END IF;
    ELSIF l>0 OR r>0 THEN
        -- A type lives wholly in one group or wholly under exclusive owner
        -- protection. The owner guards now pin the layout across waits.
        FOR shard_ref IN
            WITH h AS (SELECT v FROM unnest(handles) v)
            SELECT ref FROM (
                SELECT pgadj_p0.dense_route(a,typ,v) AS ref FROM h WHERE l>0
                UNION
                SELECT pgadj_p0.dense_route(b,typ,v) AS ref FROM h WHERE r>0
            ) routes ORDER BY ref
        LOOP
            IF shard_ref<=0 THEN
                RAISE EXCEPTION 'Dense layout changed' USING ERRCODE='40001';
            END IF;
            PERFORM pgadj_p0.lock_ref(shard_ref,false);
        END LOOP;
    END IF;
END;
$locks$ LANGUAGE plpgsql VOLATILE STRICT;

-- Caller holds both lifetime locks and the exclusive directed pair lock
-- from before the match, and has the UPDATE RETURNING result. No stale
-- edge handle is accepted from the application. The tree order can change.
CREATE FUNCTION pgadj_p0.retarget(s bigint,d bigint,typ integer,prev bigint,nxt bigint)
RETURNS void AS $move$
BEGIN
    IF prev=nxt THEN RETURN; END IF;
    IF pgadj_p0.bucket(prev)<>pgadj_p0.bucket(nxt) THEN
        RAISE EXCEPTION 'EdgeRef relocation changed bucket';
    END IF;
    PERFORM pgadj_p0.lock_existing(s,d,typ,ARRAY[prev]);
    PERFORM pgadj_p0.replace_side(s,d,typ,prev,nxt);
    IF s<>d THEN PERFORM pgadj_p0.replace_side(d,s,typ,-prev,-nxt); END IF;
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
