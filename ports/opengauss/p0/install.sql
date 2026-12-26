-- openGauss 7.0.0 single-node, PG compatibility. One private P0 fixture per DB.
BEGIN;
CREATE SCHEMA pgadj_p0;
REVOKE ALL ON SCHEMA pgadj_p0 FROM PUBLIC;
CREATE FUNCTION pgadj_p0.ref(integer,bigint,tid) RETURNS bigint
AS '$libdir/pgadj_p0','p0_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.pos(bigint) RETURNS tid
AS '$libdir/pgadj_p0','p0_tid' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.word(bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p0_word' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.walk(bigint,integer,integer DEFAULT -1) RETURNS bigint
AS '$libdir/pgadj_p0','p0_walk' LANGUAGE C STABLE STRICT NOT FENCED;

-- This is the only keyed lookup, used only to get a seed or for auditing.
CREATE TABLE pgadj_p0.vertex (
    vid bigint PRIMARY KEY, x1ref bigint NOT NULL
) WITH (storage_type=ustore);

-- Every column is a non-null int8. Ustore manages headers, TD slots and UNDO.
-- No indexes on ANY of these stores. X1 words 6..15 are five reference/EID
-- pairs. P0 exercises the first pair, not a complete adjacency list.
CREATE TABLE pgadj_p0.x1 (
    vid bigint NOT NULL, vertex_hint bigint NOT NULL DEFAULT 0,
    label_id bigint NOT NULL DEFAULT 1, writes bigint NOT NULL DEFAULT 0,
    xdref bigint NOT NULL, dense_root bigint NOT NULL,
    peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0,
    r2 bigint NOT NULL DEFAULT 0, e2 bigint NOT NULL DEFAULT 0,
    r3 bigint NOT NULL DEFAULT 0, e3 bigint NOT NULL DEFAULT 0,
    r4 bigint NOT NULL DEFAULT 0, e4 bigint NOT NULL DEFAULT 0,
    r5 bigint NOT NULL DEFAULT 0, e5 bigint NOT NULL DEFAULT 0
) WITH (storage_type=ustore,init_td=8);

-- Generate fixed-width test bodies. Never put a bytea/TOAST pointer here.
DO $layout$
DECLARE
    body text := '';
    i integer;
BEGIN
    FOR i IN 4..191 LOOP
        body := body || ', w' || i || ' bigint NOT NULL DEFAULT 0';
        IF i=127 THEN
            EXECUTE 'CREATE TABLE pgadj_p0.dense (id bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
              peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0' || body ||
              ') WITH(storage_type=ustore,init_td=8,fillfactor=20)';
        END IF;
    END LOOP;
    EXECUTE 'CREATE TABLE pgadj_p0.xd (id bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
          peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0' || body ||
          ') WITH(storage_type=ustore,init_td=8)';
END;
$layout$;

-- One-time graph. Insert from the tail so every hop points at an existing
-- node. Node 1 owns the hot directory. Its 32 leaves have independent TIDs.
CREATE FUNCTION pgadj_p0.seed(n integer) RETURNS integer AS $seed$
DECLARE
    i integer;
    t tid;
    root_ref bigint;
    xref bigint;
    dref bigint;
    tail_x1 bigint;
    tail_xd bigint;
    prev bigint := 0;
    cols text := 'id,writes,peer,eid';
    vals text := '2147483647';
BEGIN
    IF n IS NULL OR n < 2 OR n > 1000000 THEN
        RAISE EXCEPTION 'P0 fixture requires 2..1000000 vertices';
    END IF;
    LOCK TABLE pgadj_p0.vertex IN EXCLUSIVE MODE;
    IF EXISTS (SELECT 1 FROM pgadj_p0.vertex) THEN
        RAISE EXCEPTION 'P0 fixture already initialized';
    END IF;
    FOR i IN REVERSE n..1 LOOP
        IF i=1 THEN
            FOR j IN 1..32 LOOP
                INSERT INTO pgadj_p0.dense(id,peer) VALUES(j,prev) RETURNING ctid INTO t;
                vals := vals || ',' || pgadj_p0.ref(3,j,t);
                IF j>=4 THEN cols := cols || ',w' || j; END IF;
            END LOOP;
            EXECUTE 'INSERT INTO pgadj_p0.dense(' || cols || ') VALUES(' || vals || ') RETURNING ctid' INTO t;
            root_ref := pgadj_p0.ref(3,2147483647,t);
        END IF;
        INSERT INTO pgadj_p0.xd(id,peer) VALUES(i,prev) RETURNING ctid INTO t;
        dref := pgadj_p0.ref(2,i,t);
        INSERT INTO pgadj_p0.x1(vid,xdref,dense_root,peer)
            VALUES(i,dref,coalesce(root_ref,0),prev) RETURNING ctid INTO t;
        xref := pgadj_p0.ref(1,i,t);
        INSERT INTO pgadj_p0.vertex VALUES(i,xref);
        IF i=n THEN
            tail_x1 := xref;
            tail_xd := dref;
        END IF;
        prev := xref;
    END LOOP;
    -- Close the ring for arbitrarily long reads.
    UPDATE pgadj_p0.x1 SET peer=prev WHERE ctid=pgadj_p0.pos(tail_x1) RETURNING ctid INTO t;
    IF NOT FOUND OR pgadj_p0.ref(1,n,t)<>tail_x1 THEN
        RAISE EXCEPTION 'X1 moved while closing the ring';
    END IF;
    UPDATE pgadj_p0.xd SET peer=prev WHERE ctid=pgadj_p0.pos(tail_xd) RETURNING ctid INTO t;
    IF NOT FOUND OR pgadj_p0.ref(2,n,t)<>tail_xd THEN
        RAISE EXCEPTION 'XD moved while closing the ring';
    END IF;
    RETURN n;
END;
$seed$ LANGUAGE plpgsql VOLATILE;

-- One operation replaces one physical adjacency pair, never whole-graph EC.
-- No fetch/modify/store of a stale counter. UPDATE owns locking and recheck.
-- An unexpected relocation aborts the caller's transaction before publication.
CREATE FUNCTION pgadj_p0.replace_arc(r bigint, destination bigint, new_eid bigint,
                                      split_eid boolean DEFAULT false)
RETURNS bigint AS $update$
DECLARE
    k integer := (r >> 30) & 3;
    owner_id bigint := r >> 32;
    target tid := pgadj_p0.pos(r);
    actual tid;
    total bigint;
BEGIN
    IF new_eid <= 0 OR ((destination >> 30) & 3) <> 1 THEN
        RAISE EXCEPTION 'invalid edge or target';
    END IF;
    PERFORM pgadj_p0.word(destination,0);
    IF split_eid AND k<>2 THEN
        RAISE EXCEPTION 'split layout is for XD only';
    END IF;
    IF k=1 THEN
        UPDATE pgadj_p0.x1 SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND vid=owner_id RETURNING ctid,writes INTO actual,total;
    ELSIF k=2 AND split_eid THEN
        -- Control: exactly the same logical write with EID at the other end.
        UPDATE pgadj_p0.xd SET writes=writes+1,peer=destination,w191=new_eid
            WHERE ctid=target AND id=owner_id RETURNING ctid,writes INTO actual,total;
    ELSIF k=2 THEN
        UPDATE pgadj_p0.xd SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND id=owner_id RETURNING ctid,writes INTO actual,total;
    ELSIF k=3 AND owner_id BETWEEN 1 AND 32 THEN
        UPDATE pgadj_p0.dense SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND id=owner_id RETURNING ctid,writes INTO actual,total;
    ELSE
        RAISE EXCEPTION 'not a mutable P0 reference';
    END IF;
    IF NOT FOUND OR actual IS NULL OR actual <> target THEN
        RAISE EXCEPTION 'P0 reference stale or tuple moved, transaction must abort';
    END IF;
    RETURN total;
END;
$update$ LANGUAGE plpgsql VOLATILE STRICT;

REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
COMMIT;
