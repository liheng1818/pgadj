-- openGauss 7.0.0 single-node, PG compatibility. One private P0 fixture per DB.
BEGIN;
CREATE SCHEMA pgadj_p0;
REVOKE ALL ON SCHEMA pgadj_p0 FROM PUBLIC;

-- User keys are only for entering the graph. Neither adjacency nor an
-- edge stores a user key. No separate identity directory on top of Ustore.
CREATE TABLE pgadj_p0.person (
    kid bigint PRIMARY KEY, name text, x1ref bigint NOT NULL, ts bigint,
    labels text[] NOT NULL DEFAULT '{}'::text[]
) WITH (storage_type=ustore);
CREATE TABLE pgadj_p0.edge (
    src bigint NOT NULL, dst bigint NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535), ts bigint
) WITH (storage_type=ustore);

-- One mutable graph per database. Map its labels to the existing Ustore
-- projection and use the person(kid) UBTree for property seeks.
CREATE TABLE pgadj_p0.graph_mapping (
    singleton boolean PRIMARY KEY DEFAULT true CHECK(singleton),
    graph_name text NOT NULL, vertex_label text NOT NULL, edge_label text NOT NULL,
    rel_type integer NOT NULL CHECK(rel_type BETWEEN 0 AND 65535)
) WITH (storage_type=ustore);

-- Five inline arcs. Positive EdgeRef for outgoing edges and loops,
-- negative for incoming edges. Shared by sparse and mixed vertices.
CREATE TABLE pgadj_p0.x1 (
    flags bigint NOT NULL DEFAULT 0, reserved_word bigint NOT NULL DEFAULT 0,
    kid bigint NOT NULL DEFAULT 0, writes bigint NOT NULL DEFAULT 0,
    xdref bigint NOT NULL DEFAULT 0, dense_root bigint NOT NULL DEFAULT 0,
    peer bigint NOT NULL DEFAULT 0, edge_ref bigint NOT NULL DEFAULT 0,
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
    peer bigint NOT NULL, edge_ref bigint NOT NULL DEFAULT 0,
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

CREATE TABLE pgadj_p0.relationship_types(
    type_name text PRIMARY KEY,
    type_id integer NOT NULL UNIQUE CHECK(type_id BETWEEN 0 AND 65535)
) WITH (storage_type=ustore);

CREATE FUNCTION pgadj_p0.ref(integer,tid) RETURNS bigint
AS '$libdir/pgadj_p0','p0_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.pos(bigint) RETURNS tid
AS '$libdir/pgadj_p0','p0_tid' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.word(bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p0_word' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.frame(bigint) RETURNS bigint[]
AS '$libdir/pgadj_p0','p1_frame' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.walk(bigint,integer,integer DEFAULT -1) RETURNS bigint
AS '$libdir/pgadj_p0','p0_walk' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.bucket(bigint) RETURNS integer
AS '$libdir/pgadj_p0','p4_bucket' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.dense_route(bigint,integer,bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p4_route' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.arcs(bigint,integer DEFAULT -1,integer DEFAULT 0)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_arcs' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.degree_counts(bigint,integer DEFAULT -1)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_counts' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.dense_refs(bigint)
RETURNS bigint[] AS '$libdir/pgadj_p0','p13_refs' LANGUAGE C STABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.check_writer()
RETURNS void AS '$libdir/pgadj_p0','p13_check_writer' LANGUAGE C VOLATILE NOT FENCED;
CREATE FUNCTION pgadj_p0.create_person(person_key bigint, person_name text, min_shards integer DEFAULT 1)
RETURNS boolean AS '$libdir/pgadj_p0','p13_create_person' LANGUAGE C VOLATILE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.lock_ref(r bigint, share_mode boolean)
RETURNS void AS '$libdir/pgadj_p0','p13_lock_ref' LANGUAGE C VOLATILE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.edge_ref(tid) RETURNS bigint
AS '$libdir/pgadj_p0','p4_edge_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.edge_ref(tid,bigint) RETURNS bigint
AS '$libdir/pgadj_p0','p4_edge_ref' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE FUNCTION pgadj_p0.edge_tid(bigint) RETURNS tid
AS '$libdir/pgadj_p0','p4_edge_tid' LANGUAGE C IMMUTABLE STRICT NOT FENCED;
CREATE OR REPLACE FUNCTION pgadj_p0.edge_type_at(edge_key bigint, s bigint, d bigint)
RETURNS integer AS '$libdir/pgadj_p0','p13_edge_type' LANGUAGE C STABLE STRICT NOT FENCED;
\ir maintenance.sql
\ir traversal.sql
\ir cypher.sql
REVOKE ALL ON ALL TABLES IN SCHEMA pgadj_p0 FROM PUBLIC;
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA pgadj_p0 FROM PUBLIC;
COMMIT;
