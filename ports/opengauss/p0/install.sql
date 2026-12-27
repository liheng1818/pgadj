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
    kid bigint PRIMARY KEY, name text NOT NULL, x1ref bigint NOT NULL, ts bigint
) WITH (storage_type=ustore);
CREATE TABLE pgadj_p0.edge (
    eid bigint PRIMARY KEY CHECK (eid>0), src bigint NOT NULL, dst bigint NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535), ts bigint
) WITH (storage_type=ustore);

-- One mutable graph per database. Map its labels to the existing Ustore
-- projection and use the person(kid) and edge(eid) UBTrees for property seeks.
CREATE TABLE pgadj_p0.graph_mapping (
    singleton boolean PRIMARY KEY DEFAULT true CHECK(singleton),
    graph_name text NOT NULL, vertex_label text NOT NULL, edge_label text NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535)
) WITH (storage_type=ustore);
INSERT INTO pgadj_p0.graph_mapping(graph_name,vertex_label,edge_label,rel_type)
VALUES ('lb','V','R',7);
CREATE SEQUENCE pgadj_p0.cypher_eid;

-- Fixed non-null words: flags=0 for mutable vertices, 1 for the isolated
-- benchmark ring. Five inline arcs. Positive EID = outgoing, negative =
-- incoming. Self-loops take one positive slot.
CREATE TABLE pgadj_p0.x1 (
    flags bigint NOT NULL DEFAULT 0, reserved_word bigint NOT NULL DEFAULT 0,
    kid bigint NOT NULL DEFAULT 0, writes bigint NOT NULL DEFAULT 0,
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

CREATE TABLE pgadj_p0.dense (
    shard bigint NOT NULL, writes bigint NOT NULL DEFAULT 0,
    peer bigint NOT NULL, eid bigint NOT NULL DEFAULT 0,
    w4 bigint NOT NULL DEFAULT 0,
    w5 bigint NOT NULL DEFAULT 0,
    w6 bigint NOT NULL DEFAULT 0,
    w7 bigint NOT NULL DEFAULT 0,
    w8 bigint NOT NULL DEFAULT 0,
    w9 bigint NOT NULL DEFAULT 0,
    w10 bigint NOT NULL DEFAULT 0,
    w11 bigint NOT NULL DEFAULT 0,
    w12 bigint NOT NULL DEFAULT 0,
    w13 bigint NOT NULL DEFAULT 0,
    w14 bigint NOT NULL DEFAULT 0,
    w15 bigint NOT NULL DEFAULT 0,
    w16 bigint NOT NULL DEFAULT 0,
    w17 bigint NOT NULL DEFAULT 0,
    w18 bigint NOT NULL DEFAULT 0,
    w19 bigint NOT NULL DEFAULT 0,
    w20 bigint NOT NULL DEFAULT 0,
    w21 bigint NOT NULL DEFAULT 0,
    w22 bigint NOT NULL DEFAULT 0,
    w23 bigint NOT NULL DEFAULT 0,
    w24 bigint NOT NULL DEFAULT 0,
    w25 bigint NOT NULL DEFAULT 0,
    w26 bigint NOT NULL DEFAULT 0,
    w27 bigint NOT NULL DEFAULT 0,
    w28 bigint NOT NULL DEFAULT 0,
    w29 bigint NOT NULL DEFAULT 0,
    w30 bigint NOT NULL DEFAULT 0,
    w31 bigint NOT NULL DEFAULT 0,
    w32 bigint NOT NULL DEFAULT 0,
    w33 bigint NOT NULL DEFAULT 0,
    w34 bigint NOT NULL DEFAULT 0,
    w35 bigint NOT NULL DEFAULT 0,
    w36 bigint NOT NULL DEFAULT 0,
    w37 bigint NOT NULL DEFAULT 0,
    w38 bigint NOT NULL DEFAULT 0,
    w39 bigint NOT NULL DEFAULT 0,
    w40 bigint NOT NULL DEFAULT 0,
    w41 bigint NOT NULL DEFAULT 0,
    w42 bigint NOT NULL DEFAULT 0,
    w43 bigint NOT NULL DEFAULT 0,
    w44 bigint NOT NULL DEFAULT 0,
    w45 bigint NOT NULL DEFAULT 0,
    w46 bigint NOT NULL DEFAULT 0,
    w47 bigint NOT NULL DEFAULT 0,
    w48 bigint NOT NULL DEFAULT 0,
    w49 bigint NOT NULL DEFAULT 0,
    w50 bigint NOT NULL DEFAULT 0,
    w51 bigint NOT NULL DEFAULT 0,
    w52 bigint NOT NULL DEFAULT 0,
    w53 bigint NOT NULL DEFAULT 0,
    w54 bigint NOT NULL DEFAULT 0,
    w55 bigint NOT NULL DEFAULT 0,
    w56 bigint NOT NULL DEFAULT 0,
    w57 bigint NOT NULL DEFAULT 0,
    w58 bigint NOT NULL DEFAULT 0,
    w59 bigint NOT NULL DEFAULT 0,
    w60 bigint NOT NULL DEFAULT 0,
    w61 bigint NOT NULL DEFAULT 0,
    w62 bigint NOT NULL DEFAULT 0,
    w63 bigint NOT NULL DEFAULT 0,
    w64 bigint NOT NULL DEFAULT 0,
    w65 bigint NOT NULL DEFAULT 0,
    w66 bigint NOT NULL DEFAULT 0,
    w67 bigint NOT NULL DEFAULT 0,
    w68 bigint NOT NULL DEFAULT 0,
    w69 bigint NOT NULL DEFAULT 0,
    w70 bigint NOT NULL DEFAULT 0,
    w71 bigint NOT NULL DEFAULT 0,
    w72 bigint NOT NULL DEFAULT 0,
    w73 bigint NOT NULL DEFAULT 0,
    w74 bigint NOT NULL DEFAULT 0,
    w75 bigint NOT NULL DEFAULT 0,
    w76 bigint NOT NULL DEFAULT 0,
    w77 bigint NOT NULL DEFAULT 0,
    w78 bigint NOT NULL DEFAULT 0,
    w79 bigint NOT NULL DEFAULT 0,
    w80 bigint NOT NULL DEFAULT 0,
    w81 bigint NOT NULL DEFAULT 0,
    w82 bigint NOT NULL DEFAULT 0,
    w83 bigint NOT NULL DEFAULT 0,
    w84 bigint NOT NULL DEFAULT 0,
    w85 bigint NOT NULL DEFAULT 0,
    w86 bigint NOT NULL DEFAULT 0,
    w87 bigint NOT NULL DEFAULT 0,
    w88 bigint NOT NULL DEFAULT 0,
    w89 bigint NOT NULL DEFAULT 0,
    w90 bigint NOT NULL DEFAULT 0,
    w91 bigint NOT NULL DEFAULT 0,
    w92 bigint NOT NULL DEFAULT 0,
    w93 bigint NOT NULL DEFAULT 0,
    w94 bigint NOT NULL DEFAULT 0,
    w95 bigint NOT NULL DEFAULT 0,
    w96 bigint NOT NULL DEFAULT 0,
    w97 bigint NOT NULL DEFAULT 0,
    w98 bigint NOT NULL DEFAULT 0,
    w99 bigint NOT NULL DEFAULT 0,
    w100 bigint NOT NULL DEFAULT 0,
    w101 bigint NOT NULL DEFAULT 0,
    w102 bigint NOT NULL DEFAULT 0,
    w103 bigint NOT NULL DEFAULT 0,
    w104 bigint NOT NULL DEFAULT 0,
    w105 bigint NOT NULL DEFAULT 0,
    w106 bigint NOT NULL DEFAULT 0,
    w107 bigint NOT NULL DEFAULT 0,
    w108 bigint NOT NULL DEFAULT 0,
    w109 bigint NOT NULL DEFAULT 0,
    w110 bigint NOT NULL DEFAULT 0,
    w111 bigint NOT NULL DEFAULT 0,
    w112 bigint NOT NULL DEFAULT 0,
    w113 bigint NOT NULL DEFAULT 0,
    w114 bigint NOT NULL DEFAULT 0,
    w115 bigint NOT NULL DEFAULT 0,
    w116 bigint NOT NULL DEFAULT 0,
    w117 bigint NOT NULL DEFAULT 0,
    w118 bigint NOT NULL DEFAULT 0,
    w119 bigint NOT NULL DEFAULT 0,
    w120 bigint NOT NULL DEFAULT 0,
    w121 bigint NOT NULL DEFAULT 0,
    w122 bigint NOT NULL DEFAULT 0,
    w123 bigint NOT NULL DEFAULT 0,
    w124 bigint NOT NULL DEFAULT 0,
    w125 bigint NOT NULL DEFAULT 0,
    w126 bigint NOT NULL DEFAULT 0,
    w127 bigint NOT NULL DEFAULT 0
) WITH(storage_type=ustore,init_td=8,fillfactor=20);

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
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_arcs' LANGUAGE C STABLE STRICT NOT FENCED;
-- [ordinary outgoing, ordinary incoming, loops]. Counts are part of each
-- physical shard's row image, so no shared owner or group counter is written.
CREATE FUNCTION pgadj_p0.degree_counts(bigint,integer DEFAULT -1)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_counts' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.dense_refs(bigint)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_refs' LANGUAGE C STABLE STRICT NOT FENCED;

CREATE FUNCTION pgadj_p0.block_image(tag integer, x bigint, typ integer)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_image' LANGUAGE C IMMUTABLE STRICT NOT FENCED;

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
        IF array_dims(img) IS DISTINCT FROM '[1:128]' OR img[1] NOT BETWEEN -7 AND -1
           OR img[2] >> 48 <> 1 THEN RAISE EXCEPTION 'invalid Dense image'; END IF;
        IF r=0 THEN
            INSERT INTO pgadj_p0.dense VALUES($ddl$||vals||$ddl$) RETURNING ctid INTO actual;
        ELSE
            -- Compact leaf references may change in place under the exclusive owner lock.
            IF r >> 48 <> 3 OR img[1]=-4 THEN RAISE EXCEPTION 'invalid Dense update'; END IF;
            UPDATE pgadj_p0.dense SET $ddl$||assignments||$ddl$
                WHERE ctid=pgadj_p0.pos(r) AND writes=img[2]
                  AND (shard=img[1] OR (shard IN (-3,-5) AND img[1] IN (-3,-5)))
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

CREATE FUNCTION pgadj_p0.check_writer()
RETURNS void AS '$libdir/pgadj_p0','p13_check_writer' LANGUAGE C VOLATILE NOT FENCED;

-- A mutable vertex reference has no lifetime outside the graph's versioned rows and their reading snapshot.
-- The lifecycle API takes business keys. The bigint advisory-lock namespace
-- is reserved for these keys in this dedicated test database.
CREATE FUNCTION pgadj_p0.create_person(person_key bigint, person_name text, min_shards integer DEFAULT 1)
RETURNS boolean AS $create$
DECLARE
    t tid;
BEGIN
    PERFORM pgadj_p0.check_writer();
    PERFORM pg_advisory_xact_lock(person_key);
    IF min_shards NOT IN (1,2,4,8,16,32,64) THEN RAISE EXCEPTION 'invalid shard floor'; END IF;
    INSERT INTO pgadj_p0.x1(flags,reserved_word,kid) VALUES(0,min_shards,person_key) RETURNING ctid INTO t;
    INSERT INTO pgadj_p0.person(kid,name,x1ref)
        VALUES(person_key,person_name,pgadj_p0.ref(1,t));
    RETURN true;
END;
$create$ LANGUAGE plpgsql VOLATILE STRICT;

-- Two-int keys retain the store bits. X1 owners and Dense shards cannot
-- collide with each other or the bigint business-key lifetime locks.
CREATE FUNCTION pgadj_p0.lock_ref(r bigint, share_mode boolean)
RETURNS void AS '$libdir/pgadj_p0','p13_lock_ref' LANGUAGE C VOLATILE STRICT NOT FENCED;

-- Edit one private copy. A shard's header counts and pairs are always
-- published together. Self loops use one positive EID and one loop count.
CREATE FUNCTION pgadj_p0.edit_shard(img bigint[], packed bigint, signed_id bigint, removing boolean)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_shard' LANGUAGE C IMMUTABLE STRICT NOT FENCED;

CREATE FUNCTION pgadj_p0.drop_blocks(x bigint, refs bigint[])
RETURNS void AS $drop$
BEGIN
    FOR i IN 1..coalesce(array_length(refs,1),0) LOOP
        DELETE FROM pgadj_p0.dense WHERE ctid=pgadj_p0.pos(refs[i]) AND writes=x AND shard<0;
        IF NOT FOUND THEN RAISE EXCEPTION 'missing Dense block during retirement'; END IF;
    END LOOP;
END;
$drop$ LANGUAGE plpgsql VOLATILE STRICT;

\ir tree.sql

-- Only a positively identified, already partitioned type takes S. A
-- pre-lock probe never authorizes an edit. Read the route after waiting.
CREATE FUNCTION pgadj_p0.guard_route(x bigint, typ integer, edge_key bigint, deleting boolean)
RETURNS bigint AS $guard$
DECLARE
    shared_route boolean := pgadj_p0.route_probe(x,typ,edge_key,CASE WHEN deleting THEN 0 ELSE 2 END)>0;
    new_route bigint;
BEGIN
    PERFORM pgadj_p0.lock_ref(x,shared_route);
    new_route := pgadj_p0.dense_route(x,typ,edge_key);
    IF shared_route AND new_route<=0 THEN
        RAISE EXCEPTION 'Dense route changed, retry transaction' USING ERRCODE='40001';
    END IF;
    -- Zero means this transaction has the whole owner exclusively.
    RETURN CASE WHEN shared_route THEN new_route ELSE 0 END;
END;
$guard$ LANGUAGE plpgsql VOLATILE STRICT;

-- Handle-dependent operations shared by the two installation profiles.
CREATE FUNCTION pgadj_p0.edge_type_at(edge_key bigint, s bigint, d bigint)
RETURNS integer AS 'SELECT rel_type FROM pgadj_p0.edge WHERE eid=$1 AND src=$2 AND dst=$3'
LANGUAGE SQL STABLE STRICT;

CREATE FUNCTION pgadj_p0.detach_rows(x bigint, incident bigint[])
RETURNS TABLE(edge_key bigint,source_ref bigint,target_ref bigint,typ integer)
AS $rows$
BEGIN
    RETURN QUERY DELETE FROM pgadj_p0.edge
        WHERE eid=ANY(incident) AND (src=x OR dst=x) RETURNING eid,src,dst,rel_type;
END;
$rows$ LANGUAGE plpgsql VOLATILE STRICT;

-- Call only with both vertex lifetimes protected and endpoints resolved
-- after waiting. The Cypher writer can reuse those exact references.
CREATE FUNCTION pgadj_p0.lock_routes(s bigint,d bigint,edge_key bigint,typ integer,deleting boolean)
RETURNS bigint[] AS $routes$
DECLARE
    left_shard bigint;
    right_shard bigint := 0;
BEGIN
    left_shard := pgadj_p0.guard_route(least(s,d),typ,edge_key,deleting);
    IF s<>d THEN right_shard := pgadj_p0.guard_route(greatest(s,d),typ,edge_key,deleting); END IF;
    IF least(left_shard,right_shard)>0 AND left_shard<>right_shard THEN
        PERFORM pgadj_p0.lock_ref(least(left_shard,right_shard),false);
    END IF;
    IF greatest(left_shard,right_shard)>0 THEN
        PERFORM pgadj_p0.lock_ref(greatest(left_shard,right_shard),false);
    END IF;
    RETURN ARRAY[s,d,typ::bigint,CASE WHEN s<=d THEN left_shard ELSE right_shard END,
                 CASE WHEN s<=d THEN right_shard ELSE left_shard END];
END;
$routes$ LANGUAGE plpgsql VOLATILE STRICT;

-- The snapshots in these VOLATILE functions must advance after a wait.
-- No physical lock upgrade. Order all keys within each class before DML:
-- lifetime, owner, physical shard, then edge row. Null type means delete.
CREATE FUNCTION pgadj_p0.lock_pair(src_key bigint, dst_key bigint, edge_key bigint, typ integer)
RETURNS bigint[] AS $pair$
DECLARE
    s bigint;
    d bigint;
    deleting boolean := typ IS NULL;
BEGIN
    PERFORM pgadj_p0.check_writer();
    PERFORM pg_advisory_xact_lock_shared(least(src_key,dst_key));
    IF src_key<>dst_key THEN
        PERFORM pg_advisory_xact_lock_shared(greatest(src_key,dst_key));
    END IF;
    s := (SELECT x1ref FROM pgadj_p0.person WHERE kid=src_key);
    d := (SELECT x1ref FROM pgadj_p0.person WHERE kid=dst_key);
    IF s IS NULL OR d IS NULL THEN RETURN NULL; END IF;
    IF typ IS NULL THEN
        typ := pgadj_p0.edge_type_at(edge_key,s,d);
        IF typ IS NULL THEN RETURN NULL; END IF;
    END IF;
    RETURN pgadj_p0.lock_routes(s,d,edge_key,typ,deleting);
END;
$pair$ LANGUAGE plpgsql VOLATILE;

-- A mutable X1 has either its inline pairs or exactly one XDRef.
-- Within an XD size class only the XD payload changes. On migration insert
-- the new row, switch the owner, then delete the old row in this transaction.
CREATE FUNCTION pgadj_p0.write_sparse(x bigint, before_image bigint[], next_image bigint[],
                                      new_root bigint DEFAULT NULL)
RETURNS void AS $edit$
DECLARE
    target tid := pgadj_p0.pos(x);
    actual tid;
    old_ref bigint;
    new_ref bigint := 0;
BEGIN
    SELECT xdref INTO old_ref FROM pgadj_p0.x1 WHERE ctid=target AND flags=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    IF new_root IS NULL AND old_ref<>0 AND next_image[3]=before_image[3] THEN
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
    UPDATE pgadj_p0.x1 SET dense_root=coalesce(new_root,dense_root),xdref=new_ref,peer=next_image[5],eid=next_image[6],
        r2=next_image[7],e2=next_image[8],r3=next_image[9],e3=next_image[10],
        r4=next_image[11],e4=next_image[12],r5=next_image[13],e5=next_image[14]
        WHERE ctid=target AND flags=0 AND xdref=old_ref RETURNING ctid INTO actual;
    IF NOT FOUND OR actual<>target THEN RAISE EXCEPTION 'X1 moved during edit'; END IF;
    IF old_ref<>0 THEN
        DELETE FROM pgadj_p0.xd WHERE ctid=pgadj_p0.pos(old_ref) AND payload[1]=0 AND payload[2]=x;
        IF NOT FOUND THEN RAISE EXCEPTION 'missing old XD'; END IF;
    END IF;
END;
$edit$ LANGUAGE plpgsql VOLATILE;

-- Represent one complete promoted type. A small type occupies ordinary
-- directory entries until the ninth arc. Later splits only change one prefix.
CREATE FUNCTION pgadj_p0.type_entries(x bigint, typ integer, pairs bigint[])
RETURNS bigint[] AS $group$
DECLARE
    n integer := coalesce(array_length(pairs,1),0)/2;
    fanout integer := 1;
    grp bigint[] := pgadj_p0.block_image(-2,x,typ);
    batch_words bigint[];
    grp_ref bigint;
BEGIN
    IF n<=8 THEN RETURN pairs; END IF;
    fanout := greatest(1,pgadj_p0.word(x,1)::integer);
    IF fanout NOT IN (1,2,4,8,16,32,64) THEN RAISE EXCEPTION 'invalid shard floor'; END IF;
    WHILE n>fanout*45 AND fanout<64 LOOP fanout := fanout*2; END LOOP;
    grp[4] := fanout;
    FOR j IN 0..fanout-1 LOOP
        batch_words := ARRAY[]::bigint[];
        FOR i IN 1..n LOOP
            IF pgadj_p0.bucket(abs(pairs[2*i])) % fanout=j THEN
                batch_words := batch_words || ARRAY[pairs[2*i-1],pairs[2*i]];
            END IF;
        END LOOP;
        grp[9+j] := pgadj_p0.make_shard(x,typ,j,batch_words);
    END LOOP;
    FOR j IN fanout..63 LOOP grp[9+j] := grp[9+(j%fanout)]; END LOOP;
    grp_ref := pgadj_p0.put_block(grp);
    RETURN ARRAY[pgadj_p0.pack_peer(grp_ref-(2::bigint<<48),typ),0::bigint];
END;
$group$ LANGUAGE plpgsql VOLATILE STRICT;

-- Only compact types take this path. Keep group pointers intact, and
-- exchange just the directory pages under the exclusive owner lock.
CREATE FUNCTION pgadj_p0.edit_compact(x bigint, packed bigint, signed_id bigint, removing boolean)
RETURNS void AS $compact$
DECLARE
    typ integer := pgadj_p0.arc_type(packed);
    old_pages bigint[] := pgadj_p0.scan_words(x,-1,0,4);
    entries bigint[] := pgadj_p0.scan_words(x,-1,0,3);
    kept bigint[] := ARRAY[]::bigint[];
    pairs bigint[] := ARRAY[]::bigint[];
    matched boolean := false;
    root_ref bigint;
    actual tid;
BEGIN
    FOR i IN 1..array_length(entries,1)/2 LOOP
        IF pgadj_p0.arc_type(entries[2*i-1])<>typ THEN
            kept := kept || ARRAY[entries[2*i-1],entries[2*i]];
        ELSIF removing AND entries[2*i-1]=packed AND entries[2*i]=signed_id THEN
            matched := true;
        ELSE
            pairs := pairs || ARRAY[entries[2*i-1],entries[2*i]];
        END IF;
    END LOOP;
    IF removing AND NOT matched THEN RAISE EXCEPTION 'missing compact adjacency'; END IF;
    IF NOT removing THEN pairs := pairs || ARRAY[packed,signed_id]; END IF;
    root_ref := pgadj_p0.build_directory(x,kept || pgadj_p0.type_entries(x,typ,pairs));
    UPDATE pgadj_p0.x1 SET dense_root=root_ref WHERE ctid=pgadj_p0.pos(x) AND flags=0
        RETURNING ctid INTO actual;
    IF NOT FOUND OR actual<>pgadj_p0.pos(x) THEN RAISE EXCEPTION 'compact owner moved'; END IF;
    PERFORM pgadj_p0.drop_blocks(x,old_pages);
END;
$compact$ LANGUAGE plpgsql VOLATILE STRICT;

-- Include the new arc in the histogram. Move whole types, largest first,
-- with deterministic type-id ties, until at most 62 sparse pairs remain.
CREATE FUNCTION pgadj_p0.promote(x bigint, old_frame bigint[], packed bigint, signed_id bigint)
RETURNS void AS $promote$
DECLARE
    entries bigint[] := pgadj_p0.scan_words(x,-1,0,3);
    old_pages bigint[] := pgadj_p0.scan_words(x,-1,0,4);
    source_words bigint[] := old_frame || ARRAY[packed,signed_id];
    moved integer[] := ARRAY[]::integer[];
    pairs bigint[];
    after_frame bigint[];
    remaining integer := 95;
    typ integer;
    cap integer;
    root_ref bigint;
    j integer := 0;
BEGIN
    FOR typ IN SELECT pgadj_p0.arc_type(source_words[3+2*k]) AS t
               FROM generate_series(1,95) k GROUP BY t ORDER BY count(*) DESC,t LOOP
        pairs := ARRAY[]::bigint[];
        FOR i IN 1..95 LOOP
            IF pgadj_p0.arc_type(source_words[3+2*i])=typ THEN
                pairs := pairs || ARRAY[source_words[3+2*i],source_words[4+2*i]];
                remaining := remaining-1;
            END IF;
        END LOOP;
        entries := entries || pgadj_p0.type_entries(x,typ,pairs);
        moved := array_append(moved,typ);
        EXIT WHEN remaining<=62;
    END LOOP;
    cap := CASE WHEN remaining<=5 THEN 5 WHEN remaining<=14 THEN 14
                WHEN remaining<=30 THEN 30 ELSE 62 END;
    after_frame := ARRAY[0::bigint,x,cap,remaining] || array_fill(0::bigint,ARRAY[2*cap]);
    FOR i IN 1..95 LOOP
        IF NOT (pgadj_p0.arc_type(source_words[3+2*i])=ANY(moved)) THEN
            after_frame[5+2*j] := source_words[3+2*i];
            after_frame[6+2*j] := source_words[4+2*i];
            j := j+1;
        END IF;
    END LOOP;
    IF j<>remaining OR j>62 THEN RAISE EXCEPTION 'inconsistent Dense promotion'; END IF;
    root_ref := pgadj_p0.build_directory(x,entries);
    PERFORM pgadj_p0.write_sparse(x,old_frame,after_frame,root_ref);
    PERFORM pgadj_p0.drop_blocks(x,old_pages);
END;
$promote$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.edit_side(x bigint, other_x bigint, signed_id bigint,
                                   edge_type integer, removing boolean, structural boolean DEFAULT false)
RETURNS void AS $side$
DECLARE
    dest bigint := pgadj_p0.dense_route(x,edge_type,abs(signed_id));
    packed bigint := pgadj_p0.pack_peer(other_x,edge_type);
    img bigint[];
BEGIN
    IF dest>0 THEN
        PERFORM pgadj_p0.write_shard(x,edge_type,dest,packed,signed_id,removing,structural);
    ELSIF dest<0 THEN
        PERFORM pgadj_p0.edit_compact(x,packed,signed_id,removing);
    ELSE
        img := pgadj_p0.frame(x);
        IF NOT removing AND img[4]=94 THEN
            PERFORM pgadj_p0.promote(x,img,packed,signed_id);
        ELSE
            PERFORM pgadj_p0.write_sparse(x,img,pgadj_p0.edit_frame(img,x,packed,signed_id,removing));
        END IF;
    END IF;
END;
$side$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.add_edge(src_key bigint, dst_key bigint, edge_key bigint, edge_type integer DEFAULT 1)
RETURNS boolean AS $add$
DECLARE
    endpoints bigint[];
    s bigint;
    d bigint;
BEGIN
    IF edge_key<=0 THEN RAISE EXCEPTION 'expected positive EID'; END IF;
    endpoints := pgadj_p0.lock_pair(src_key,dst_key,edge_key,edge_type);
    IF endpoints IS NULL THEN RETURN false; END IF;
    s := endpoints[1];
    d := endpoints[2];
    INSERT INTO pgadj_p0.edge(eid,src,dst,rel_type) VALUES(edge_key,s,d,edge_type);
    IF d<s THEN PERFORM pgadj_p0.edit_side(d,s,-edge_key,edge_type,false,endpoints[5]=0); END IF;
    PERFORM pgadj_p0.edit_side(s,d,edge_key,edge_type,false,endpoints[4]=0);
    IF d>s THEN PERFORM pgadj_p0.edit_side(d,s,-edge_key,edge_type,false,endpoints[5]=0); END IF;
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
    endpoints := pgadj_p0.lock_pair(src_key,dst_key,edge_key,NULL);
    IF endpoints IS NULL THEN RETURN false; END IF;
    s := endpoints[1];
    d := endpoints[2];
    FOR e IN DELETE FROM pgadj_p0.edge
        WHERE eid=edge_key AND src=s AND dst=d AND rel_type=endpoints[3] RETURNING rel_type LOOP
        IF d<s THEN PERFORM pgadj_p0.edit_side(d,s,-edge_key,e.rel_type,true); END IF;
        PERFORM pgadj_p0.edit_side(s,d,edge_key,e.rel_type,true);
        IF d>s THEN PERFORM pgadj_p0.edit_side(d,s,-edge_key,e.rel_type,true); END IF;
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
    blocks bigint[];
    old_ref bigint;
    incident bigint[];
    owners bigint[];
    owner_ref bigint;
    removed integer := 0;
    i integer;
    e record;
BEGIN
    PERFORM pgadj_p0.check_writer();
    PERFORM pg_advisory_xact_lock(person_key);
    x := (SELECT x1ref FROM pgadj_p0.person WHERE kid=person_key);
    IF x IS NULL THEN RETURN false; END IF;
    target := pgadj_p0.pos(x);
    -- The exclusive lifetime lock rules out new edges. Another DETACH can
    -- still remove a shared edge or shrink our XD. Peek only to plan locks,
    -- then discard this adjacency image and re-read the current route.
    arcs := pgadj_p0.arcs(x);
    owners := ARRAY[x];
    FOR i IN 1..(coalesce(array_length(arcs,1),0)/2) LOOP
        owners := array_append(owners,pgadj_p0.peer_ref(arcs[2*i-1]));
    END LOOP;
    FOR owner_ref IN SELECT DISTINCT v FROM unnest(owners) v ORDER BY v LOOP
        PERFORM pgadj_p0.lock_ref(owner_ref,false);
    END LOOP;
    SELECT xdref INTO old_ref FROM pgadj_p0.x1 WHERE ctid=target AND flags=0;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    arcs := pgadj_p0.arcs(x);
    blocks := pgadj_p0.dense_refs(x);
    IF NOT detach AND (coalesce(array_length(arcs,1),0)/2)<>0 THEN
        RAISE EXCEPTION 'person still has relationships';
    END IF;
    -- All owners are locked exclusively here, including their Dense routes.
    -- Only the transaction that removes an edge may edit the opposite X1.
    -- A competing delete of that endpoint has to resolve the same edge.
    IF detach AND (coalesce(array_length(arcs,1),0)/2)>0 THEN
        FOR i IN 1..(coalesce(array_length(arcs,1),0)/2) LOOP
            IF NOT (pgadj_p0.peer_ref(arcs[2*i-1])=ANY(owners)) THEN
                RAISE EXCEPTION 'adjacency changed during detach';
            END IF;
            incident := array_append(incident,abs(arcs[2*i]));
        END LOOP;
        FOR e IN SELECT * FROM pgadj_p0.detach_rows(x,incident) LOOP
            removed := removed+1;
            IF e.source_ref<>x THEN PERFORM pgadj_p0.edit_side(e.source_ref,x,e.edge_key,e.typ,true); END IF;
            IF e.target_ref<>x THEN PERFORM pgadj_p0.edit_side(e.target_ref,x,-e.edge_key,e.typ,true); END IF;
        END LOOP;
        IF removed<>(coalesce(array_length(arcs,1),0)/2) THEN RAISE EXCEPTION 'incomplete detach'; END IF;
    END IF;
    DELETE FROM pgadj_p0.x1 WHERE ctid=target AND flags=0 AND xdref=old_ref;
    IF NOT FOUND THEN RAISE EXCEPTION 'missing or immutable X1'; END IF;
    IF old_ref<>0 THEN
        DELETE FROM pgadj_p0.xd WHERE ctid=pgadj_p0.pos(old_ref) AND payload[1]=0 AND payload[2]=x;
        IF NOT FOUND THEN RAISE EXCEPTION 'missing detached XD'; END IF;
    END IF;
    PERFORM pgadj_p0.drop_blocks(x,blocks);
    DELETE FROM pgadj_p0.person WHERE kid=person_key AND x1ref=x;
    IF NOT FOUND THEN RAISE EXCEPTION 'person changed during delete'; END IF;
    RETURN true;
END;
$delete$ LANGUAGE plpgsql VOLATILE STRICT;

\ir maintenance.sql
\ir traversal.sql
\ir cypher.sql

REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
COMMIT;
