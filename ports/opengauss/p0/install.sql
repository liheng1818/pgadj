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
CREATE FUNCTION pgadj_p0.frame(bigint) RETURNS bigint[]
AS '$libdir/pgadj_p0','p1_frame' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.edit_frame(bigint[],bigint,bigint,bigint,boolean) RETURNS bigint[]
AS '$libdir/pgadj_p0','p1_edit' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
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

-- The four capacity classes share one relation. STORAGE PLAIN keeps
-- each frame inline; no array null bitmap, compression or TOAST indirection.
CREATE TABLE pgadj_p0.xd (
    payload bigint[] NOT NULL CHECK(array_length(payload,1) IN (32,64,128,192))
) WITH(storage_type=ustore,init_td=8);
ALTER TABLE pgadj_p0.xd ALTER COLUMN payload SET STORAGE PLAIN;

DO $layout$
DECLARE
    body text := '';
    i integer;
BEGIN
    FOR i IN 4..127 LOOP
        body := body || ', w' || i || ' bigint NOT NULL DEFAULT 0';
    END LOOP;
    EXECUTE 'CREATE TABLE pgadj_p0.dense (shard bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
        peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0' || body ||
        ') WITH(storage_type=ustore,init_td=8,fillfactor=20)';
END;
$layout$;

-- Mutable Dense blocks share the fixed 128-word P0 relation, using negative
-- record tags. Positions below are one-based. See dense.h for the reader.
CREATE FUNCTION pgadj_p0.bucket(bigint) RETURNS integer
AS '$libdir/pgadj_p0','p2_bucket' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.dense_record(bigint,bigint) RETURNS bigint[]
AS '$libdir/pgadj_p0','p2_record' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.dense_route(bigint,integer,bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p2_route' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.scan_words(bigint,integer,integer,integer) RETURNS bigint[]
AS '$libdir/pgadj_p0','p2_scan' LANGUAGE C STABLE STRICT NOT FENCED;

CREATE FUNCTION pgadj_p0.arcs(bigint,integer DEFAULT -1,integer DEFAULT 0)
RETURNS bigint[] AS 'SELECT pgadj_p0.scan_words($1,$2,$3,0)' LANGUAGE SQL STABLE STRICT;
CREATE FUNCTION pgadj_p0.dense_refs(bigint)
RETURNS bigint[] AS 'SELECT pgadj_p0.scan_words($1,-1,0,2)' LANGUAGE SQL STABLE STRICT;

CREATE FUNCTION pgadj_p0.block_image(tag integer, x bigint, typ integer)
RETURNS bigint[] AS $image$
    SELECT ARRAY[$1::bigint,$2,$3::bigint] || array_fill(0::bigint,ARRAY[125])
$image$ LANGUAGE SQL IMMUTABLE STRICT;

-- Generate fixed column expressions once at installation, not per edge.
-- Dense updates target an existing shard, checking owner, type and ordinal.
DO $writer$
DECLARE
    vals text := '';
    assignments text := '';
    col text;
BEGIN
    FOR i IN 1..128 LOOP
        col := CASE i WHEN 1 THEN 'shard' WHEN 2 THEN 'writes'
               WHEN 3 THEN 'peer' WHEN 4 THEN 'eid' ELSE 'w'||(i-1) END;
        IF i>1 THEN
            vals := vals||',';
            assignments := assignments||',';
        END IF;
        vals := vals||'img['||i||']';
        assignments := assignments||col||'=img['||i||']';
    END LOOP;
    EXECUTE $ddl$CREATE FUNCTION pgadj_p0.put_block(img bigint[], r bigint DEFAULT 0)
    RETURNS bigint AS $put$
    DECLARE
        actual tid;
    BEGIN
        IF array_dims(img) IS DISTINCT FROM '[1:128]' OR img[1] NOT BETWEEN -4 AND -1
           OR img[2] >> 48 <> 1 THEN RAISE EXCEPTION 'invalid Dense image'; END IF;
        IF r=0 THEN
            INSERT INTO pgadj_p0.dense VALUES($ddl$||vals||$ddl$) RETURNING ctid INTO actual;
        ELSE
            IF r >> 48 <> 3 OR img[1]<>-3 THEN RAISE EXCEPTION 'invalid Dense update'; END IF;
            UPDATE pgadj_p0.dense SET $ddl$||assignments||$ddl$
                WHERE ctid=pgadj_p0.pos(r) AND shard=-3 AND writes=img[2]
                  AND peer=img[3] AND w4=img[5] RETURNING ctid INTO actual;
            IF NOT FOUND OR actual<>pgadj_p0.pos(r) THEN RAISE EXCEPTION 'Dense shard moved'; END IF;
        END IF;
        RETURN pgadj_p0.ref(3,actual);
    END;
    $put$ LANGUAGE plpgsql VOLATILE STRICT;$ddl$;
END;
$writer$;

-- Directory leaves hold either an ordinary pair or (type + Group TID, 0).
-- Rebuild directory pages only on structural changes. Leave referenced
-- groups/shards in place. The caller publishes the root and retires old pages.
CREATE FUNCTION pgadj_p0.build_directory(x bigint, items bigint[])
RETURNS bigint AS $dir$
DECLARE
    n integer := coalesce(array_length(items,1),0)/2;
    img bigint[];
    pages bigint[] := ARRAY[]::bigint[];
    parents bigint[];
    i integer;
    typ integer;
    last_type integer := -1;
    used integer := 0;
BEGIN
    IF n=0 THEN RETURN 0; END IF;
    IF n=1 AND items[2]=0 THEN
        RETURN (3::bigint<<48) | (items[1] & 281474976710655);
    END IF;
    img := pgadj_p0.block_image(-1,x,-1);
    FOR i IN SELECT j FROM generate_series(1,n) j
             ORDER BY pgadj_p0.arc_type(items[2*j-1]),j LOOP
        typ := pgadj_p0.arc_type(items[2*i-1]);
        -- Leave room for all eight records of the next compact type.
        IF used>52 AND last_type<>typ THEN
            img[4] := used;
            pages := pages || ARRAY[last_type::bigint,pgadj_p0.put_block(img)];
            img := pgadj_p0.block_image(-1,x,-1);
            used := 0;
        END IF;
        IF used>=60 THEN RAISE EXCEPTION 'compact type too large'; END IF;
        img[9+2*used] := items[2*i-1];
        img[10+2*used] := items[2*i];
        used := used+1;
        last_type := typ;
    END LOOP;
    img[4] := used;
    pages := pages || ARRAY[last_type::bigint,pgadj_p0.put_block(img)];
    WHILE array_length(pages,1)>2 LOOP
        parents := ARRAY[]::bigint[];
        n := array_length(pages,1)/2;
        i := 1;
        WHILE i<=n LOOP
            used := least(60,n-i+1);
            img := pgadj_p0.block_image(-4,x,-1);
            img[4] := used;
            FOR j IN 1..2*used LOOP img[8+j] := pages[2*i-2+j]; END LOOP;
            i := i+used;
            parents := parents || ARRAY[pages[2*i-2],pgadj_p0.put_block(img)];
        END LOOP;
        pages := parents;
    END LOOP;
    RETURN pages[2];
END;
$dir$ LANGUAGE plpgsql VOLATILE STRICT;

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
        INSERT INTO pgadj_p0.xd(payload)
            VALUES(ARRAY[1::bigint,0,prev,0] || array_fill(0::bigint,ARRAY[188])) RETURNING ctid INTO t;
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
    UPDATE pgadj_p0.xd SET payload[3]=prev WHERE ctid=pgadj_p0.pos(tail_xd) RETURNING ctid INTO t;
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
        UPDATE pgadj_p0.xd SET payload[2]=payload[2]+1,payload[3]=destination,payload[192]=new_eid
            WHERE ctid=target AND payload[1]=1 RETURNING ctid,payload[2] INTO actual,total;
    ELSIF k=2 THEN
        UPDATE pgadj_p0.xd SET payload[2]=payload[2]+1,payload[3]=destination,payload[4]=new_eid
            WHERE ctid=target AND payload[1]=1 RETURNING ctid,payload[2] INTO actual,total;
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

-- The two-int lock namespace is disjoint from the bigint business-key
-- locks. Split at bit 24 so both arguments fit in signed int4. In P1 there
-- is exactly one writable sparse row per owner. Serialize its writers *before*
-- choosing X1 or XD, with no lock upgrade and no X1 tuple lock for XD edits.
-- Snapshot readers take neither advisory lock.
CREATE FUNCTION pgadj_p0.lock_sparse(x bigint)
RETURNS void AS $lock$
BEGIN
    IF x >> 48 <> 1 THEN RAISE EXCEPTION 'invalid sparse owner'; END IF;
    PERFORM pg_advisory_xact_lock((x >> 24)::integer,(x & 16777215)::integer);
END;
$lock$ LANGUAGE plpgsql VOLATILE STRICT;

-- Business-key lifetime locks first, then the complete physical write set.
-- Never wait on a new owner lock while holding an edge row lock.
CREATE FUNCTION pgadj_p0.lock_pair(src_key bigint, dst_key bigint)
RETURNS bigint[] AS $pair$
DECLARE
    s bigint;
    d bigint;
BEGIN
    PERFORM pg_advisory_xact_lock_shared(least(src_key,dst_key));
    IF src_key<>dst_key THEN
        PERFORM pg_advisory_xact_lock_shared(greatest(src_key,dst_key));
    END IF;
    s := (SELECT x1ref FROM pgadj_p0.person WHERE kid=src_key);
    d := (SELECT x1ref FROM pgadj_p0.person WHERE kid=dst_key);
    IF s IS NULL OR d IS NULL THEN RETURN NULL; END IF;
    PERFORM pgadj_p0.lock_sparse(least(s,d));
    IF s<>d THEN PERFORM pgadj_p0.lock_sparse(greatest(s,d)); END IF;
    RETURN ARRAY[s,d];
END;
$pair$ LANGUAGE plpgsql VOLATILE STRICT;

-- A mutable X1 has either its inline pairs or exactly one XDRef.
-- Within an XD size class only the XD payload changes. On migration insert
-- the new row, switch the owner, then delete the old row in this transaction.
CREATE FUNCTION pgadj_p0.edit_sparse(x bigint, other_x bigint, signed_eid bigint,
                                     edge_type integer, removing boolean)
RETURNS void AS $edit$
DECLARE
    target tid := pgadj_p0.pos(x);
    actual tid;
    old_ref bigint;
    new_ref bigint := 0;
    before_image bigint[];
    next_image bigint[];
BEGIN
    SELECT xdref INTO old_ref FROM pgadj_p0.x1
        WHERE ctid=target AND flags=0 AND dense_root=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    before_image := pgadj_p0.frame(x);
    next_image := pgadj_p0.edit_frame(before_image,x,pgadj_p0.pack_peer(other_x,edge_type),
                                      signed_eid,removing);
    IF old_ref<>0 AND next_image[3]=before_image[3] THEN
        UPDATE pgadj_p0.xd SET payload=next_image
            WHERE ctid=pgadj_p0.pos(old_ref) AND payload=before_image
            RETURNING ctid INTO actual;
        IF NOT FOUND OR actual<>pgadj_p0.pos(old_ref) THEN
            RAISE EXCEPTION 'XD moved during edit';
        END IF;
        RETURN;
    END IF;
    IF next_image[3]>5 THEN
        INSERT INTO pgadj_p0.xd(payload) VALUES(next_image) RETURNING ctid INTO actual;
        new_ref := pgadj_p0.ref(2,actual);
        next_image := array_fill(0::bigint,ARRAY[14]);
    END IF;
    UPDATE pgadj_p0.x1 SET xdref=new_ref,peer=next_image[5],eid=next_image[6],
        r2=next_image[7],e2=next_image[8],r3=next_image[9],e3=next_image[10],
        r4=next_image[11],e4=next_image[12],r5=next_image[13],e5=next_image[14]
        WHERE ctid=target AND flags=0 AND xdref=old_ref RETURNING ctid INTO actual;
    IF NOT FOUND OR actual<>target THEN RAISE EXCEPTION 'X1 moved during edit'; END IF;
    IF old_ref<>0 THEN
        DELETE FROM pgadj_p0.xd WHERE ctid=pgadj_p0.pos(old_ref) AND payload[1]=0 AND payload[2]=x;
        IF NOT FOUND THEN RAISE EXCEPTION 'missing old XD'; END IF;
    END IF;
END;
$edit$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.add_edge(src_key bigint, dst_key bigint, edge_key bigint, edge_type integer DEFAULT 1)
RETURNS boolean AS $add$
DECLARE
    endpoints bigint[];
    s bigint;
    d bigint;
BEGIN
    IF edge_key<=0 THEN RAISE EXCEPTION 'expected positive EID'; END IF;
    endpoints := pgadj_p0.lock_pair(src_key,dst_key);
    IF endpoints IS NULL THEN RETURN false; END IF;
    s := endpoints[1];
    d := endpoints[2];
    INSERT INTO pgadj_p0.edge(eid,src,dst,rel_type) VALUES(edge_key,s,d,edge_type);
    IF d<s THEN PERFORM pgadj_p0.edit_sparse(d,s,-edge_key,edge_type,false); END IF;
    PERFORM pgadj_p0.edit_sparse(s,d,edge_key,edge_type,false);
    IF d>s THEN PERFORM pgadj_p0.edit_sparse(d,s,-edge_key,edge_type,false); END IF;
    RETURN true;
END;
$add$ LANGUAGE plpgsql VOLATILE STRICT;

-- Match both directed endpoints as well as the EID. Negative signs are
-- internal to incoming adjacency, including when a peer has parallel edges.
CREATE FUNCTION pgadj_p0.delete_edge(src_key bigint, dst_key bigint, edge_key bigint)
RETURNS boolean AS $remove$
DECLARE
    endpoints bigint[];
    s bigint;
    d bigint;
    e record;
BEGIN
    endpoints := pgadj_p0.lock_pair(src_key,dst_key);
    IF endpoints IS NULL THEN RETURN false; END IF;
    s := endpoints[1];
    d := endpoints[2];
    FOR e IN DELETE FROM pgadj_p0.edge
        WHERE eid=edge_key AND src=s AND dst=d RETURNING rel_type LOOP
        IF d<s THEN PERFORM pgadj_p0.edit_sparse(d,s,-edge_key,e.rel_type,true); END IF;
        PERFORM pgadj_p0.edit_sparse(s,d,edge_key,e.rel_type,true);
        IF d>s THEN PERFORM pgadj_p0.edit_sparse(d,s,-edge_key,e.rel_type,true); END IF;
        RETURN true;
    END LOOP;
    RETURN false;
END;
$remove$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.delete_person(person_key bigint, detach boolean DEFAULT false)
RETURNS boolean AS $delete$
DECLARE
    x bigint;
    target tid;
    arcs bigint[];
    old_ref bigint;
    incident bigint[];
    owners bigint[];
    owner_ref bigint;
    removed integer := 0;
    i integer;
    e record;
BEGIN
    PERFORM pg_advisory_xact_lock(person_key);
    x := (SELECT x1ref FROM pgadj_p0.person WHERE kid=person_key);
    IF x IS NULL THEN RETURN false; END IF;
    target := pgadj_p0.pos(x);
    -- The exclusive lifetime lock rules out new edges. Another DETACH can
    -- still remove a shared edge or shrink our XD. Peek only to plan locks,
    -- then discard this adjacency image and re-read the current route.
    arcs := pgadj_p0.frame(x);
    owners := ARRAY[x];
    FOR i IN 1..arcs[4] LOOP
        owners := array_append(owners,pgadj_p0.peer_ref(arcs[3+2*i]));
    END LOOP;
    FOR owner_ref IN SELECT DISTINCT v FROM unnest(owners) v ORDER BY v LOOP
        PERFORM pgadj_p0.lock_sparse(owner_ref);
    END LOOP;
    SELECT xdref INTO old_ref FROM pgadj_p0.x1 WHERE ctid=target AND flags=0 AND dense_root=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    arcs := pgadj_p0.frame(x);
    IF NOT detach AND arcs[4]<>0 THEN
        RAISE EXCEPTION 'person still has relationships';
    END IF;
    -- Only the transaction that removes an edge may edit the opposite X1.
    -- A competing delete of that endpoint has to resolve the same edge.
    IF detach AND arcs[4]>0 THEN
        FOR i IN 1..arcs[4] LOOP
            IF NOT (pgadj_p0.peer_ref(arcs[3+2*i])=ANY(owners)) THEN
                RAISE EXCEPTION 'adjacency changed during detach';
            END IF;
            incident := array_append(incident,abs(arcs[4+2*i]));
        END LOOP;
        FOR e IN DELETE FROM pgadj_p0.edge
            WHERE eid=ANY(incident) AND (src=x OR dst=x) RETURNING eid,src,dst,rel_type LOOP
            removed := removed+1;
            IF e.src<>x THEN PERFORM pgadj_p0.edit_sparse(e.src,x,e.eid,e.rel_type,true); END IF;
            IF e.dst<>x THEN PERFORM pgadj_p0.edit_sparse(e.dst,x,-e.eid,e.rel_type,true); END IF;
        END LOOP;
        IF removed<>arcs[4] THEN RAISE EXCEPTION 'incomplete detach'; END IF;
    END IF;
    DELETE FROM pgadj_p0.x1 WHERE ctid=target AND flags=0 AND xdref=old_ref AND dense_root=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    IF old_ref<>0 THEN
        DELETE FROM pgadj_p0.xd WHERE ctid=pgadj_p0.pos(old_ref) AND payload[1]=0 AND payload[2]=x;
        IF NOT FOUND THEN RAISE EXCEPTION 'missing detached XD'; END IF;
    END IF;
    DELETE FROM pgadj_p0.person WHERE kid=person_key AND x1ref=x;
    IF NOT FOUND THEN RAISE EXCEPTION 'person changed during delete'; END IF;
    RETURN true;
END;
$delete$ LANGUAGE plpgsql VOLATILE STRICT;

REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
COMMIT;
