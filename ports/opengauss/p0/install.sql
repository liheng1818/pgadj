-- openGauss 7.0.0 single-node, PG compatibility. One private P0 fixture per DB.
BEGIN;
CREATE SCHEMA pgadj_p0;
REVOKE ALL ON SCHEMA pgadj_p0 FROM PUBLIC;
CREATE FUNCTION pgadj_p0.ref(integer,tid) RETURNS bigint
AS '$libdir/pgadj_p0','p0_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.pack_peer(bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p1_pack_peer' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.peer_ref(bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p1_peer' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.arc_type(bigint) RETURNS integer
AS '$libdir/pgadj_p0','p1_type' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.pos(bigint) RETURNS tid
AS '$libdir/pgadj_p0','p0_tid' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.word(bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p0_word' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.walk(bigint,integer,integer DEFAULT -1) RETURNS bigint
AS '$libdir/pgadj_p0','p0_walk' LANGUAGE C STABLE STRICT NOT FENCED;

-- User keys are only for entering the graph. Neither adjacency nor an
-- edge stores a user key. No separate identity directory on top of Ustore.
CREATE TABLE pgadj_p0.person (
    kid bigint PRIMARY KEY, name text NOT NULL, x1ref bigint NOT NULL
) WITH (storage_type=ustore);
CREATE TABLE pgadj_p0.edge (
    eid bigint PRIMARY KEY CHECK (eid>0), src bigint NOT NULL, dst bigint NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535)
) WITH (storage_type=ustore);

-- Fixed non-null words: flags=0 for mutable vertices, 1 for the isolated
-- benchmark ring. Five inline arcs. Positive EID = outgoing, negative =
-- incoming. Self-loops take one positive slot.
CREATE TABLE pgadj_p0.x1 (
    flags bigint NOT NULL DEFAULT 0, reserved_word bigint NOT NULL DEFAULT 0,
    label_id bigint NOT NULL DEFAULT 1, writes bigint NOT NULL DEFAULT 0,
    xdref bigint NOT NULL DEFAULT 0, dense_root bigint NOT NULL DEFAULT 0,
    peer bigint NOT NULL DEFAULT 0, eid bigint NOT NULL DEFAULT 0,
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
            EXECUTE 'CREATE TABLE pgadj_p0.dense (shard bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
              peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0' || body ||
              ') WITH(storage_type=ustore,init_td=8,fillfactor=20)';
        END IF;
    END LOOP;
    EXECUTE 'CREATE TABLE pgadj_p0.xd (flags bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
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
    cols text := 'shard,writes,peer,eid';
    vals text := '0';
BEGIN
    IF n IS NULL OR n < 2 OR n > 1000000 THEN
        RAISE EXCEPTION 'P0 fixture requires 2..1000000 vertices';
    END IF;
    LOCK TABLE pgadj_p0.person IN EXCLUSIVE MODE;
    IF EXISTS (SELECT 1 FROM pgadj_p0.person) THEN
        RAISE EXCEPTION 'P0 fixture already initialized';
    END IF;
    FOR i IN REVERSE n..1 LOOP
        IF i=1 THEN
            FOR j IN 1..32 LOOP
                INSERT INTO pgadj_p0.dense(shard,peer) VALUES(j,prev) RETURNING ctid INTO t;
                vals := vals || ',' || pgadj_p0.ref(3,t);
                IF j>=4 THEN cols := cols || ',w' || j; END IF;
            END LOOP;
            EXECUTE 'INSERT INTO pgadj_p0.dense(' || cols || ') VALUES(' || vals || ') RETURNING ctid' INTO t;
            root_ref := pgadj_p0.ref(3,t);
        END IF;
        INSERT INTO pgadj_p0.xd(flags,peer) VALUES(1,prev) RETURNING ctid INTO t;
        dref := pgadj_p0.ref(2,t);
        INSERT INTO pgadj_p0.x1(flags,xdref,dense_root,peer)
            VALUES(1,dref,coalesce(root_ref,0),prev) RETURNING ctid INTO t;
        xref := pgadj_p0.ref(1,t);
        INSERT INTO pgadj_p0.person VALUES(i,'bench-'||i,xref);
        IF i=n THEN
            tail_x1 := xref;
            tail_xd := dref;
        END IF;
        prev := xref;
    END LOOP;
    -- Close the ring for arbitrarily long reads.
    UPDATE pgadj_p0.x1 SET peer=prev WHERE ctid=pgadj_p0.pos(tail_x1) RETURNING ctid INTO t;
    IF NOT FOUND OR pgadj_p0.ref(1,t)<>tail_x1 THEN
        RAISE EXCEPTION 'X1 moved while closing the ring';
    END IF;
    UPDATE pgadj_p0.xd SET peer=prev WHERE ctid=pgadj_p0.pos(tail_xd) RETURNING ctid INTO t;
    IF NOT FOUND OR pgadj_p0.ref(2,t)<>tail_xd THEN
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
    k integer := r >> 48;
    target tid := pgadj_p0.pos(r);
    actual tid;
    total bigint;
BEGIN
    IF new_eid <= 0 OR (destination >> 48) <> 1 THEN
        RAISE EXCEPTION 'invalid edge or target';
    END IF;
    IF pgadj_p0.word(destination,0)<>1 THEN
        RAISE EXCEPTION 'replace_arc requires a fixed benchmark target';
    END IF;
    IF split_eid AND k<>2 THEN
        RAISE EXCEPTION 'split layout is for XD only';
    END IF;
    IF k=1 THEN
        UPDATE pgadj_p0.x1 SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND flags=1 RETURNING ctid,writes INTO actual,total;
    ELSIF k=2 AND split_eid THEN
        -- Control: exactly the same logical write with EID at the other end.
        UPDATE pgadj_p0.xd SET writes=writes+1,peer=destination,w191=new_eid
            WHERE ctid=target AND flags=1 RETURNING ctid,writes INTO actual,total;
    ELSIF k=2 THEN
        UPDATE pgadj_p0.xd SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND flags=1 RETURNING ctid,writes INTO actual,total;
    ELSIF k=3 THEN
        UPDATE pgadj_p0.dense SET writes=writes+1,peer=destination,eid=new_eid
            WHERE ctid=target AND shard BETWEEN 1 AND 32 RETURNING ctid,writes INTO actual,total;
    ELSE
        RAISE EXCEPTION 'not a mutable P0 reference';
    END IF;
    IF NOT FOUND OR actual IS NULL OR actual <> target THEN
        RAISE EXCEPTION 'P0 reference stale or tuple moved, transaction must abort';
    END IF;
    RETURN total;
END;
$update$ LANGUAGE plpgsql VOLATILE STRICT;

-- Mutable P0 vertices use only the five inline slots. A reference has no
-- lifetime outside the graph's versioned rows and their reading snapshot.
-- The lifecycle API takes business keys. The bigint advisory-lock namespace
-- is reserved for these keys in this dedicated test database.
CREATE FUNCTION pgadj_p0.create_person(person_key bigint, person_name text)
RETURNS boolean AS $create$
DECLARE
    t tid;
BEGIN
    PERFORM pg_advisory_xact_lock(person_key);
    INSERT INTO pgadj_p0.x1(flags) VALUES(0) RETURNING ctid INTO t;
    INSERT INTO pgadj_p0.person(kid,name,x1ref)
        VALUES(person_key,person_name,pgadj_p0.ref(1,t));
    RETURN true;
END;
$create$ LANGUAGE plpgsql VOLATILE STRICT;

-- Private helper. The caller holds the endpoint locks or is removing an
-- edge it just deleted. Lock before reading the arrays to avoid lost writes.
CREATE FUNCTION pgadj_p0.edit_inline(x bigint, other_x bigint, signed_eid bigint, edge_type integer, removing boolean)
RETURNS void AS $edit$
DECLARE
    target tid := pgadj_p0.pos(x);
    actual tid;
    row_x record;
    peers bigint[];
    ids bigint[];
    j integer;
    slot_no integer := 0;
    encoded bigint := pgadj_p0.pack_peer(other_x,edge_type);
BEGIN
    IF (x >> 48)<>1 OR (other_x >> 48)<>1 OR signed_eid=0 THEN
        RAISE EXCEPTION 'invalid inline arc';
    END IF;
    SELECT * INTO row_x
        FROM pgadj_p0.x1 WHERE ctid=target AND flags=0 FOR UPDATE;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    peers := ARRAY[row_x.peer,row_x.r2,row_x.r3,row_x.r4,row_x.r5];
    ids := ARRAY[row_x.eid,row_x.e2,row_x.e3,row_x.e4,row_x.e5];
    FOR j IN 1..5 LOOP
        IF (removing AND ids[j]=signed_eid AND peers[j]=encoded)
            OR (NOT removing AND ids[j]=0) THEN
            slot_no := j;
            EXIT;
        END IF;
    END LOOP;
    IF slot_no=0 THEN
        IF removing THEN RAISE EXCEPTION 'missing reverse adjacency'; END IF;
        RAISE EXCEPTION 'P0 inline capacity exceeded';
    END IF;
    IF removing THEN
        -- Keep the occupied prefix dense, including the first walk slot.
        FOR j IN slot_no..4 LOOP
            peers[j] := peers[j+1];
            ids[j] := ids[j+1];
        END LOOP;
        peers[5] := 0;
        ids[5] := 0;
    ELSE
        peers[slot_no] := encoded;
        ids[slot_no] := signed_eid;
    END IF;
    UPDATE pgadj_p0.x1 SET peer=peers[1],eid=ids[1],r2=peers[2],e2=ids[2],
        r3=peers[3],e3=ids[3],r4=peers[4],e4=ids[4],r5=peers[5],e5=ids[5],
        writes=writes+1 WHERE ctid=target AND flags=0 RETURNING ctid INTO actual;
    IF NOT FOUND OR actual<>target THEN RAISE EXCEPTION 'X1 moved during edit'; END IF;
END;
$edit$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.add_edge(src_key bigint, dst_key bigint, edge_key bigint, edge_type integer DEFAULT 1)
RETURNS boolean AS $add$
DECLARE
    s bigint;
    d bigint;
BEGIN
    IF edge_key<=0 THEN RAISE EXCEPTION 'expected positive EID'; END IF;
    PERFORM pg_advisory_xact_lock_shared(least(src_key,dst_key));
    IF src_key<>dst_key THEN
        PERFORM pg_advisory_xact_lock_shared(greatest(src_key,dst_key));
    END IF;
    -- Resolve both endpoints after waiting. Never trust a caller-cached TID.
    s := (SELECT x1ref FROM pgadj_p0.person WHERE kid=src_key);
    d := (SELECT x1ref FROM pgadj_p0.person WHERE kid=dst_key);
    IF s IS NULL OR d IS NULL THEN RETURN false; END IF;
    INSERT INTO pgadj_p0.edge(eid,src,dst,rel_type) VALUES(edge_key,s,d,edge_type);
    -- Take X1 row locks in physical order, including for reciprocal edges.
    IF d<s THEN PERFORM pgadj_p0.edit_inline(d,s,-edge_key,edge_type,false); END IF;
    PERFORM pgadj_p0.edit_inline(s,d,edge_key,edge_type,false);
    IF d>s THEN PERFORM pgadj_p0.edit_inline(d,s,-edge_key,edge_type,false); END IF;
    RETURN true;
END;
$add$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.delete_person(person_key bigint, detach boolean DEFAULT false)
RETURNS boolean AS $delete$
DECLARE
    x bigint;
    target tid;
    arcs record;
    e record;
BEGIN
    PERFORM pg_advisory_xact_lock(person_key);
    x := (SELECT x1ref FROM pgadj_p0.person WHERE kid=person_key);
    IF x IS NULL THEN RETURN false; END IF;
    target := pgadj_p0.pos(x);
    SELECT eid,e2,e3,e4,e5 INTO arcs FROM pgadj_p0.x1
        WHERE ctid=target AND flags=0 AND xdref=0 AND dense_root=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    IF NOT detach AND arcs.eid<>0 THEN
        RAISE EXCEPTION 'person still has relationships';
    END IF;
    -- Only the transaction that removes an edge may edit the opposite X1.
    -- A competing delete of that endpoint has to resolve the same edge.
    -- Get EIDs from the inline adjacency, without a source/destination index.
    IF detach AND arcs.eid<>0 THEN
        FOR e IN DELETE FROM pgadj_p0.edge
            WHERE eid IN (abs(arcs.eid),abs(arcs.e2),abs(arcs.e3),abs(arcs.e4),abs(arcs.e5))
              AND (src=x OR dst=x) RETURNING eid,src,dst,rel_type LOOP
            IF e.src<>x THEN PERFORM pgadj_p0.edit_inline(e.src,x,e.eid,e.rel_type,true); END IF;
            IF e.dst<>x THEN PERFORM pgadj_p0.edit_inline(e.dst,x,-e.eid,e.rel_type,true); END IF;
        END LOOP;
    END IF;
    DELETE FROM pgadj_p0.x1 WHERE ctid=target AND flags=0 AND xdref=0 AND dense_root=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    DELETE FROM pgadj_p0.person WHERE kid=person_key AND x1ref=x;
    IF NOT FOUND THEN RAISE EXCEPTION 'person changed during delete'; END IF;
    RETURN true;
END;
$delete$ LANGUAGE plpgsql VOLATILE STRICT;

REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
COMMIT;
