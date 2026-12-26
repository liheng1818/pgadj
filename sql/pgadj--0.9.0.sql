-- pgadj J11, versioned frozen vertex and edge coverage. Run only on an isolated PostgreSQL 18 instance.
CREATE SCHEMA pgadj;
REVOKE ALL ON SCHEMA pgadj FROM PUBLIC;
CREATE FUNCTION pgadj.store_handler(internal) RETURNS table_am_handler
AS 'MODULE_PATHNAME','pgadj_store_handler' LANGUAGE C STRICT;
CREATE FUNCTION pgadj.bind_handler(internal) RETURNS index_am_handler
AS 'MODULE_PATHNAME','pgadj_bind_handler' LANGUAGE C STRICT;
CREATE ACCESS METHOD pgadj_store TYPE TABLE HANDLER pgadj.store_handler;
CREATE ACCESS METHOD pgadj_bind TYPE INDEX HANDLER pgadj.bind_handler;
CREATE OPERATOR CLASS pgadj.int8_ops DEFAULT FOR TYPE bigint USING pgadj_bind
AS OPERATOR 1 pg_catalog.= (bigint,bigint);
CREATE OPERATOR CLASS pgadj.int4_ops DEFAULT FOR TYPE integer USING pgadj_bind
AS OPERATOR 1 pg_catalog.= (integer,integer);

CREATE FUNCTION pgadj._initialize(oid,bigint,bigint,integer,int,bigint,oid,int DEFAULT 0,int DEFAULT 0) RETURNS void
AS 'MODULE_PATHNAME','pgadj_initialize' LANGUAGE C STRICT;
CREATE FUNCTION pgadj._link(oid,oid,oid) RETURNS void
AS 'MODULE_PATHNAME','pgadj_link' LANGUAGE C STRICT;
CREATE FUNCTION pgadj._validate(oid,bigint,bigint,integer,oid,int,bigint,int DEFAULT 0,int DEFAULT 0,text[] DEFAULT '{}') RETURNS bigint
AS 'MODULE_PATHNAME','pgadj_validate' LANGUAGE C STRICT;
CREATE FUNCTION pgadj._make_binding(oid,bigint,bigint,integer,oid,int,bigint,oid,oid,oid,int DEFAULT 0,int DEFAULT 0,text[] DEFAULT '{}') RETURNS oid
AS 'MODULE_PATHNAME','pgadj_make_binding' LANGUAGE C STRICT;
CREATE FUNCTION pgadj.address(bigint,text) RETURNS jsonb
AS 'MODULE_PATHNAME','pgadj_address' LANGUAGE C STRICT IMMUTABLE;
CREATE FUNCTION pgadj._read_node(oid,bigint,bigint,oid,oid,int,bigint,bigint,oid,oid,int,int) RETURNS jsonb
AS 'MODULE_PATHNAME','pgadj_read_node' LANGUAGE C STRICT;
CREATE FUNCTION pgadj._check_span(int,bigint,bigint) RETURNS void
AS 'MODULE_PATHNAME','pgadj_check_span' LANGUAGE C STRICT;
CREATE SEQUENCE pgadj.ids AS bigint NO CYCLE;
CREATE TABLE pgadj.registry(
 name text PRIMARY KEY CHECK (name<>''),
 graph_id bigint UNIQUE NOT NULL, generation bigint UNIQUE NOT NULL,
 layout int NOT NULL CHECK(layout BETWEEN 0 AND 2), maxvid bigint NOT NULL CHECK(maxvid>=0),
 state text NOT NULL CHECK (state=CASE WHEN layout=0 THEN 'FROZEN_A' ELSE 'FROZEN_D' END),
 v oid UNIQUE NOT NULL,e oid UNIQUE NOT NULL, CHECK (v<>e),
 vi oid NOT NULL, ei oid NOT NULL, node oid NOT NULL, rxd oid NOT NULL, dense oid NOT NULL,
 file_ids oid[] NOT NULL, signature text NOT NULL,
 node_include text[] NOT NULL DEFAULT '{}',
 vertex_attr int NOT NULL DEFAULT 0 CHECK(vertex_attr BETWEEN 0 AND 1600),
 cover int NOT NULL DEFAULT 0 CHECK(cover=0 OR (cover>>16 BETWEEN 1 AND 1600 AND (cover&65535) BETWEEN 1 AND 32767))
);
REVOKE ALL ON TABLE pgadj.registry FROM PUBLIC;

-- Sparse MVCC directory for topology only (label, route, optional inline arcs). A hash probe needs
-- an exact recheck of the generation and VID. The graph writer serializes
-- first insertion. Ordinary VACUUM can remove obsolete slot versions.
CREATE TABLE pgadj.slot_history(
    gen bigint NOT NULL REFERENCES pgadj.registry(generation) ON DELETE CASCADE,
    vid bigint NOT NULL CHECK(vid>0), image bytea NOT NULL CHECK(octet_length(image) IN (2,18,66,90))
) WITH (fillfactor=80);
CREATE INDEX slot_by_vid ON pgadj.slot_history USING hash(vid);
REVOKE ALL ON pgadj.slot_history FROM PUBLIC;
CREATE FUNCTION pgadj._writing(oid,int) RETURNS boolean
AS 'MODULE_PATHNAME','pgadj_writing' LANGUAGE C VOLATILE STRICT PARALLEL UNSAFE;

CREATE FUNCTION pgadj._freeze() RETURNS trigger
LANGUAGE plpgsql AS $$
BEGIN
 IF TG_LEVEL='STATEMENT' AND pgadj._writing(TG_RELID,
       CASE TG_OP WHEN 'INSERT' THEN 1 WHEN 'UPDATE' THEN 2 WHEN 'DELETE' THEN 3 ELSE 0 END) THEN
    RETURN NULL;
 END IF;
 RAISE EXCEPTION 'pgadj: graph % is frozen in the static graph build',TG_ARGV[0] USING ERRCODE='55000';
END $$;

-- Both base heaps must be locked in the same order on all control paths.
CREATE FUNCTION pgadj._lock_pair(v oid,e oid,mode text) RETURNS void
LANGUAGE plpgsql SET search_path=pg_catalog,pgadj AS $$
DECLARE h oid;
BEGIN
 IF mode NOT IN ('SHARE','ACCESS EXCLUSIVE','ACCESS SHARE') OR mode IS NULL OR v=e THEN
   RAISE EXCEPTION 'invalid pair or lock mode';
 END IF;
 FOREACH h IN ARRAY ARRAY[least(v,e),greatest(v,e)] LOOP
   IF NOT EXISTS(SELECT 1 FROM pg_class c JOIN pg_am a ON a.oid=c.relam
     WHERE c.oid=h AND c.relkind='r' AND c.relpersistence='p' AND a.amname='heap'
       AND NOT c.relispartition AND NOT c.relrowsecurity AND NOT c.relisshared
       AND c.relnamespace NOT IN ('pg_catalog'::regnamespace,'pgadj'::regnamespace)
       AND NOT EXISTS (SELECT FROM pg_inherits i WHERE i.inhparent=h OR i.inhrelid=h)) THEN
     RAISE EXCEPTION 'pgadj: unsupported or missing heap %',h USING ERRCODE='55000';
   END IF;
   EXECUTE format('LOCK TABLE ONLY %s IN %s MODE',h::regclass,mode);
 END LOOP;
END $$;

CREATE FUNCTION pgadj._signature(v oid,e oid) RETURNS text
LANGUAGE sql STABLE SET search_path=pg_catalog AS $$
 SELECT string_agg(concat_ws('/',attrelid,attnum,attname,atttypid,atttypmod,attnotnull,
    attisdropped,attgenerated,attcollation),',' ORDER BY attrelid,attnum)
 FROM pg_attribute WHERE attrelid IN (v,e) AND attnum>0
$$;
CREATE FUNCTION pgadj._files(r pgadj.registry) RETURNS oid[]
LANGUAGE sql STABLE SET search_path=pg_catalog AS $$
 SELECT ARRAY[pg_relation_filenode(r.v),pg_relation_filenode(r.e),
   pg_relation_filenode(r.vi),pg_relation_filenode(r.ei),
   pg_relation_filenode(r.node),pg_relation_filenode(r.rxd),pg_relation_filenode(r.dense)]
$$;

-- Reopen all members and check their generation and physical identity.
CREATE FUNCTION pgadj._bound(g text,check_indexes boolean DEFAULT true) RETURNS pgadj.registry
LANGUAGE plpgsql VOLATILE STRICT SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry; n int;
BEGIN
 SELECT * INTO STRICT r FROM pgadj.registry t WHERE t.name=g;
 PERFORM pgadj._lock_pair(r.v,r.e,'ACCESS SHARE');
 IF pgadj._signature(r.v,r.e) IS DISTINCT FROM r.signature THEN
   RAISE EXCEPTION 'pgadj: changed heap layout' USING ERRCODE='55000';
 END IF;
 SELECT count(*) INTO n FROM pg_trigger
 WHERE tgrelid IN (r.v,r.e) AND tgname='pgadj_frozen' AND tgenabled='A'
 AND tgfoid='pgadj._freeze()'::regprocedure AND tgtype=62;
 IF n<>2 THEN RAISE EXCEPTION 'pgadj: missing frozen guard' USING ERRCODE='55000',
   DETAIL=format('SQL binding: generation %s, heaps %s and %s, matching triggers %s.',r.generation,r.v,r.e,n); END IF;
 IF check_indexes THEN
 PERFORM pgadj._validate(r.vi,r.graph_id,r.generation,4,r.v,r.layout,r.maxvid,r.cover,r.vertex_attr,r.node_include);
 PERFORM pgadj._validate(r.ei,r.graph_id,r.generation,5,r.e,r.layout,r.maxvid,r.cover,r.vertex_attr);
 END IF;
 IF pgadj._files(r) IS DISTINCT FROM r.file_ids THEN
    RAISE EXCEPTION 'pgadj: physical file identity changed' USING ERRCODE='55000';
 END IF;
 RETURN r;
END $$;

CREATE FUNCTION pgadj._inspect(g text,lookup_vid bigint,filter_type int DEFAULT 0,filter_dir int DEFAULT 2) RETURNS jsonb
LANGUAGE plpgsql VOLATILE SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry; vc bigint; ec bigint;
BEGIN
 r:=pgadj._bound(g,lookup_vid IS NOT NULL);
 IF lookup_vid IS NOT NULL THEN
   IF r.layout=0 THEN RAISE EXCEPTION 'pgadj: control-only graph' USING ERRCODE='55000'; END IF;
   RETURN pgadj._read_node(r.node,r.graph_id,r.generation,r.v,r.e,r.layout,lookup_vid,r.maxvid,r.rxd,r.dense,filter_type,filter_dir);
 END IF;
 vc:=pgadj._validate(r.vi,r.graph_id,r.generation,4,r.v,r.layout,r.maxvid,r.cover,r.vertex_attr,r.node_include);
 ec:=pgadj._validate(r.ei,r.graph_id,r.generation,5,r.e,r.layout,r.maxvid,r.cover,r.vertex_attr);
 PERFORM pgadj._validate(r.rxd,r.graph_id,r.generation,2,0::oid,r.layout,r.maxvid,r.cover,r.vertex_attr);
 PERFORM pgadj._validate(r.dense,r.graph_id,r.generation,3,0::oid,r.layout,r.maxvid,r.cover,r.vertex_attr);
 IF pgadj._validate(r.node,r.graph_id,r.generation,1,0::oid,r.layout,r.maxvid,r.cover,r.vertex_attr) <>
    (CASE WHEN r.layout>0 THEN r.v::bigint ELSE 0 END) THEN
   RAISE EXCEPTION 'pgadj: wrong vertex owner' USING ERRCODE='55000';
 END IF;
 RETURN jsonb_build_object('graph',g,'id',r.graph_id,'generation',r.generation,
    'state',r.state,'build_vertex_roots',vc,'build_edge_roots',ec,
    'layout',CASE WHEN r.layout=2 THEN 'W64' ELSE 'C32' END,
    'max_vid',r.maxvid,'node_bytes',CASE WHEN r.layout=2 THEN 104 ELSE 80 END,
    'edge_bytes',CASE WHEN r.layout=2 THEN 24 ELSE 16 END,'coverage',r.cover<>0,
    'node_include',r.node_include,
    'vertex_coverage',r.vertex_attr<>0,
    'vertex_column',(SELECT attname FROM pg_attribute WHERE attrelid=r.v AND attnum=r.vertex_attr AND attnum>0),
    'cover_type',nullif(r.cover&65535,0),
    'cover_column',(SELECT attname FROM pg_attribute WHERE attrelid=r.e AND attnum=(r.cover>>16) AND attnum>0),
    'covered_edge_bytes',CASE WHEN r.cover=0 THEN NULL WHEN r.layout=2 THEN 32 ELSE 24 END,
    'packed_edge_bytes',CASE WHEN r.cover=0 THEN NULL ELSE 16 END,
    'node',r.node::bigint,'rxd',r.rxd::bigint,'dense',r.dense::bigint);
END $$;

CREATE FUNCTION pgadj.graph_status(g text) RETURNS jsonb
LANGUAGE sql VOLATILE STRICT SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._inspect(g,NULL)
$$;
CREATE FUNCTION pgadj.node(g text, vid bigint) RETURNS jsonb
LANGUAGE sql VOLATILE STRICT SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._inspect(g,vid)
$$;

CREATE FUNCTION pgadj.expand(g text,vid bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text,root_tid tid,visible_tid tid)
AS 'MODULE_PATHNAME','pgadj_expand' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.expand_into(g text,vid bigint,target bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text,root_tid tid,visible_tid tid)
AS 'MODULE_PATHNAME','pgadj_expand_into' LANGUAGE C VOLATILE;

-- Topology has no exact-TID or uncovered property projection.
CREATE FUNCTION pgadj.walk(g text,vid bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text)
AS 'MODULE_PATHNAME','pgadj_walk' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.walk_into(g text,vid bigint,target bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text)
AS 'MODULE_PATHNAME','pgadj_walk_into' LANGUAGE C VOLATILE;

-- Return the bound bigint column for every requested type. Types outside
-- the INCLUDE policy retain compact keys and fetch the visible heap tuple.
CREATE FUNCTION pgadj.walk_property(g text,vid bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text,edge_value bigint)
AS 'MODULE_PATHNAME','pgadj_walk_property' LANGUAGE C VOLATILE;
CREATE FUNCTION pgadj.walk_property_into(g text,vid bigint,target bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,eid bigint,type_id int,dir text,edge_value bigint)
AS 'MODULE_PATHNAME','pgadj_walk_property_into' LANGUAGE C VOLATILE;
CREATE FUNCTION pgadj.bfs_min(g text,vid bigint,max_depth int,direction text,kind int,min_value bigint)
RETURNS TABLE(neighbor bigint,distance int)
AS 'MODULE_PATHNAME','pgadj_bfs' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.degree(g text,vid bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS bigint AS 'MODULE_PATHNAME','pgadj_degree' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.bfs(g text,vid bigint,max_depth int,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS TABLE(neighbor bigint,distance int)
AS 'MODULE_PATHNAME','pgadj_bfs' LANGUAGE C VOLATILE;

-- Omit vertex_property for the bound column. An explicitly requested
-- stored bigint can also use the snapshot-aware heap fallback.
CREATE FUNCTION pgadj.bfs_vertex(g text,vid bigint,max_depth int,direction text DEFAULT 'BOTH',
    kind int DEFAULT NULL,vertex_property text DEFAULT NULL,min_edge_value bigint DEFAULT NULL)
RETURNS TABLE(neighbor bigint,distance int,vertex_value bigint)
AS 'MODULE_PATHNAME','pgadj_bfs' LANGUAGE C VOLATILE;

-- Narrow numeric projection using the same policy as bfs_project.
CREATE FUNCTION pgadj.bfs_vertex(g text,vid bigint,max_depth int,direction text,
    kind int,vertex_property text,min_edge_value bigint,mode text)
RETURNS TABLE(neighbor bigint,distance int,vertex_value bigint)
AS 'MODULE_PATHNAME','pgadj_bfs_value' LANGUAGE C VOLATILE;

-- Return two stored text columns from one MVCC-visible vertex version.
CREATE FUNCTION pgadj.bfs_text(g text,vid bigint,max_depth int,direction text,kind int,
    col1 text,col2 text,mode text DEFAULT 'auto')
RETURNS TABLE(neighbor bigint,distance int,value1 text,value2 text)
AS 'MODULE_PATHNAME','pgadj_bfs' LANGUAGE C VOLATILE;

-- Adaptive typed projection. Omitted output columns are SQL NULL.
CREATE FUNCTION pgadj.bfs_project(g text,vid bigint,max_depth int,direction text,kind int,
    number_col text DEFAULT NULL,col1 text DEFAULT NULL,col2 text DEFAULT NULL,mode text DEFAULT 'auto')
RETURNS TABLE(neighbor bigint,distance int,value1 text,value2 text,vertex_value bigint)
AS 'MODULE_PATHNAME','pgadj_bfs' LANGUAGE C VOLATILE;

-- Project edge metadata and neighbor columns across multiple start VIDs.
CREATE FUNCTION pgadj.expand_project(g text,sources bigint[],direction text,kinds int[],with_edge boolean,
    number_col text DEFAULT NULL,col1 text DEFAULT NULL,col2 text DEFAULT NULL,mode text DEFAULT 'auto')
RETURNS TABLE(source_vid bigint,neighbor bigint,eid bigint,type_id int,edge_value bigint,
              vertex_value bigint,value1 text,value2 text)
AS 'MODULE_PATHNAME','pgadj_expand_project' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj._candidate_support(internal) RETURNS internal
AS 'MODULE_PATHNAME','pgadj_candidate_support' LANGUAGE C STRICT;

-- Matches through the complete layer containing the kth match.
-- Use ORDER BY distance, ... LIMIT k in the surrounding query.
CREATE FUNCTION pgadj.bfs_candidates(g text,vid bigint,max_depth int,direction text,kind int,
    targets bigint[],k int) RETURNS TABLE(neighbor bigint,distance int)
AS 'MODULE_PATHNAME','pgadj_bfs_candidates' LANGUAGE C VOLATILE SUPPORT pgadj._candidate_support;

-- Explicit strategy controls for diagnostics. Results within a layer
-- have no guaranteed order. Use ORDER BY for stable tie-breaking.
CREATE FUNCTION pgadj.bfs_candidates(g text,vid bigint,max_depth int,direction text,kind int,
    targets bigint[],k int,strategy text) RETURNS TABLE(neighbor bigint,distance int)
AS 'MODULE_PATHNAME','pgadj_bfs_candidates' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.has_edge(g text,vid bigint,target bigint,direction text DEFAULT 'BOTH',kind int DEFAULT NULL)
RETURNS boolean AS 'MODULE_PATHNAME','pgadj_has_edge' LANGUAGE C VOLATILE;

CREATE FUNCTION pgadj.common(g text,l bigint,r bigint,kind int,direction text DEFAULT 'OUT',strategy text DEFAULT 'auto')
RETURNS TABLE(neighbor bigint,left_count bigint,right_count bigint)
AS 'MODULE_PATHNAME','pgadj_common' LANGUAGE C VOLATILE STRICT;

CREATE FUNCTION pgadj.last_scan() RETURNS jsonb
AS 'MODULE_PATHNAME','pgadj_last_scan' LANGUAGE C VOLATILE;
CREATE FUNCTION pgadj.dense_info(g text,vid bigint,kind int DEFAULT NULL) RETURNS jsonb
AS 'MODULE_PATHNAME','pgadj_dense_info' LANGUAGE C VOLATILE;


CREATE FUNCTION pgadj._build(g text, h1 oid,h2 oid,keep_id bigint,fmt text,edge_type int DEFAULT 0,edge_property text DEFAULT NULL,vertex_property text DEFAULT NULL,attrs text[] DEFAULT '{}',reserve_vid bigint DEFAULT 0) RETURNS jsonb
LANGUAGE plpgsql SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry; h oid; obj oid; i int; q text; st oid[]; required int; vc bigint; vc_max bigint; att int;
BEGIN
 IF NOT current_setting('is_superuser')::boolean THEN RAISE EXCEPTION 'pgadj administrator required'; END IF;
 IF g IS NULL OR g='' OR h1 IS NULL OR h2 IS NULL THEN RAISE EXCEPTION 'invalid graph'; END IF;
 LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
 PERFORM pgadj._lock_pair(h1,h2,'SHARE');
 IF EXISTS (SELECT FROM pgadj.registry x WHERE x.v IN(h1,h2) OR x.e IN(h1,h2) OR x.name=g) THEN
   RAISE EXCEPTION 'pgadj: graph or heap is already bound';
 END IF;
 SELECT count(*) INTO required FROM pg_attribute WHERE attnum>0 AND NOT attisdropped AND attnotnull AND
   ((attrelid=h1 AND ((attname='vid' AND atttypid='int8'::regtype) OR (attname='label_id' AND atttypid='int4'::regtype)))
    OR (attrelid=h2 AND ((attname IN ('eid','src','dst') AND atttypid='int8'::regtype) OR (attname='type_id' AND atttypid='int4'::regtype))));
 IF required<>6 THEN RAISE EXCEPTION 'pgadj: expected non-null vid/label_id and src/dst/eid/type_id'; END IF;
 r.name:=g; r.graph_id:=coalesce(keep_id,nextval('pgadj.ids'));
 r.generation:=nextval('pgadj.ids'); r.v:=h1; r.e:=h2;
 r.layout:=CASE fmt WHEN 'A' THEN 0 WHEN 'C32' THEN 1 WHEN 'W64' THEN 2 ELSE -1 END;
 IF r.layout<0 THEN RAISE EXCEPTION 'invalid layout' USING ERRCODE='22023'; END IF;
 IF attrs IS NULL OR (cardinality(attrs)>0 AND (r.layout=0 OR cardinality(attrs)<>3 OR
        array_ndims(attrs)<>1 OR array_lower(attrs,1)<>1 OR array_position(attrs,NULL) IS NOT NULL OR
        (SELECT count(DISTINCT a) FROM unnest(attrs) a)<>3 OR
        EXISTS(SELECT FROM unnest(attrs) a WHERE a IN ('vid','label_id',vertex_property)))) THEN
   RAISE EXCEPTION 'expected three distinct non-key NODE payload columns' USING ERRCODE='22023';
 END IF;
 r.node_include:=attrs;
 r.vertex_attr:=0;
 IF vertex_property IS NOT NULL THEN
   SELECT attnum INTO att FROM pg_attribute WHERE attrelid=h1 AND attnum>0 AND NOT attisdropped
     AND attname::text=vertex_property AND attname<>'vid' AND atttypid='int8'::regtype AND attgenerated<>'v';
   IF att IS NULL OR r.layout=0 THEN
     RAISE EXCEPTION 'pgadj: expected one stored non-key bigint vertex property' USING ERRCODE='22023';
   END IF;
   r.vertex_attr:=att;
 END IF;
 r.cover:=0;
 IF edge_type IS DISTINCT FROM 0 OR edge_property IS NOT NULL THEN
   IF edge_type IS NULL OR edge_type NOT BETWEEN 1 AND 32767 OR edge_property IS NULL OR
      edge_property IN ('src','dst','eid','type_id') OR r.layout=0 THEN
     RAISE EXCEPTION 'pgadj: expected an edge type and one non-key bigint column' USING ERRCODE='22023';
   END IF;
   SELECT attnum INTO att FROM pg_attribute WHERE attrelid=h2 AND attnum>0 AND NOT attisdropped
       AND attname::text=edge_property AND atttypid='int8'::regtype AND attgenerated<>'v';
   IF att IS NULL THEN
     RAISE EXCEPTION 'pgadj: missing or invalid stored bigint edge property' USING ERRCODE='22023';
   END IF;
   r.cover:=(att<<16) | edge_type;
 END IF;
 r.maxvid:=0;
 r.state:=CASE WHEN r.layout=0 THEN 'FROZEN_A' ELSE 'FROZEN_D' END;
 IF r.layout>0 THEN
   FOREACH h IN ARRAY ARRAY[h1,h2] LOOP
     IF NOT EXISTS (SELECT FROM pg_index ix JOIN pg_attribute a ON
        a.attrelid=ix.indrelid AND a.attnum=ix.indkey[0]
        WHERE ix.indrelid=h AND ix.indisunique AND ix.indisvalid AND ix.indimmediate
          AND ix.indnkeyatts=1 AND ix.indpred IS NULL AND ix.indexprs IS NULL
          AND a.attname=(CASE WHEN h=h1 THEN 'vid' ELSE 'eid' END)) THEN
       RAISE EXCEPTION 'pgadj: expected immediate unique VID and EID keys' USING ERRCODE='55000';
     END IF;
   END LOOP;
   EXECUTE format('SELECT coalesce(max(vid),0),count(*) FROM ONLY %s',h1::regclass) INTO r.maxvid,vc;
   r.maxvid:=greatest(r.maxvid,reserve_vid);
   PERFORM pgadj._check_span(r.layout,r.maxvid,vc);
 END IF;
 FOREACH h IN ARRAY ARRAY[h1,h2] LOOP
   EXECUTE format('CREATE TRIGGER pgadj_frozen BEFORE INSERT OR UPDATE OR DELETE OR TRUNCATE ON %s FOR EACH STATEMENT EXECUTE FUNCTION pgadj._freeze(%L)',h::regclass,g);
   EXECUTE format('ALTER TABLE %s ENABLE ALWAYS TRIGGER pgadj_frozen',h::regclass);
 END LOOP;
 IF r.layout=0 THEN
   r.vi:=pgadj._make_binding(h1,r.graph_id,r.generation,4,0::oid,0,0,h1,0::oid,0::oid);
   r.ei:=pgadj._make_binding(h2,r.graph_id,r.generation,5,0::oid,0,0,h1,0::oid,0::oid);
 END IF;
 FOR i IN 1..3 LOOP
   q:=format('pgadj.%I',(ARRAY['node_','rxd_','dense_'])[i]||r.generation);
   EXECUTE format('CREATE TABLE %s (marker bigint) USING pgadj_store',q);
   EXECUTE format('REVOKE ALL ON %s FROM PUBLIC',q);
   EXECUTE format('CREATE TRIGGER pgadj_no_truncate BEFORE TRUNCATE ON %s FOR EACH STATEMENT EXECUTE FUNCTION pgadj._freeze(%L)',q,g);
   EXECUTE format('ALTER TABLE %s ENABLE ALWAYS TRIGGER pgadj_no_truncate',q);
   obj:=q::regclass;
   PERFORM pgadj._initialize(obj,r.graph_id,r.generation,i,r.layout,r.maxvid,
      CASE WHEN r.layout=0 THEN 0::oid ELSE h1 END,r.cover,r.vertex_attr);
   st:=array_append(st,obj);
 END LOOP;
 r.node:=st[1];r.rxd:=st[2];r.dense:=st[3];
 IF r.layout>0 THEN
    -- Each generation owns its allocators. Dropping the NODE store drops
    -- both sequences. CACHE 1 also allows explicit staged IDs to advance
    -- a sequence under the exclusive writer gate without stale ranges.
    FOR i IN 1..2 LOOP
      q:=format('pgadj.%I',(CASE WHEN i=1 THEN 'vid_' ELSE 'eid_' END)||r.generation);
      EXECUTE format('CREATE SEQUENCE %s AS bigint CACHE 1 OWNED BY %s.marker',q,r.node::regclass);
      EXECUTE format('SELECT max(%I) FROM ONLY %s',CASE WHEN i=1 THEN 'vid' ELSE 'eid' END,
                     (CASE WHEN i=1 THEN h1 ELSE h2 END)::regclass) INTO vc_max;
      IF vc_max>0 THEN PERFORM setval(q::regclass,vc_max,true); END IF;
    END LOOP;
    r.vi:=pgadj._make_binding(h1,r.graph_id,r.generation,4,r.node,r.layout,r.maxvid,h1,r.rxd,r.dense,r.cover,r.vertex_attr,r.node_include);
    r.ei:=pgadj._make_binding(h2,r.graph_id,r.generation,5,r.node,r.layout,r.maxvid,h1,r.rxd,r.dense,r.cover,r.vertex_attr,r.node_include);
    IF pgadj._validate(r.vi,r.graph_id,r.generation,4,h1,r.layout,r.maxvid,r.cover,r.vertex_attr,r.node_include)<>vc THEN
       RAISE EXCEPTION 'vertex snapshot changed during build' USING ERRCODE='55000';
    END IF;
 END IF;
 FOREACH obj IN ARRAY st LOOP
    PERFORM pgadj._link(obj,r.vi,r.ei);
 END LOOP;
 r.file_ids:=pgadj._files(r);
 r.signature:=pgadj._signature(h1,h2);
 INSERT INTO pgadj.registry SELECT r.*;
 RETURN pgadj.graph_status(g);
END $$;

CREATE FUNCTION pgadj.create_graph_index(g text,v regclass,e regclass,fmt text DEFAULT 'C32') RETURNS jsonb
LANGUAGE sql VOLATILE STRICT SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._build(g,v::oid,e::oid,NULL,fmt)
$$;

CREATE FUNCTION pgadj.create_graph_index(g text,v regclass,e regclass,fmt text,edge_type int,edge_property text)
RETURNS jsonb LANGUAGE sql VOLATILE SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._build(g,v::oid,e::oid,NULL,fmt,edge_type,edge_property)
$$;

CREATE FUNCTION pgadj.create_graph_index(g text,v regclass,e regclass,fmt text,vertex_property text)
RETURNS jsonb LANGUAGE sql VOLATILE SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._build(g,v::oid,e::oid,NULL,fmt,0,NULL,vertex_property)
$$;

CREATE FUNCTION pgadj.create_graph_index(g text,v regclass,e regclass,fmt text,edge_type int,edge_property text,vertex_property text)
RETURNS jsonb LANGUAGE sql VOLATILE SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._build(g,v::oid,e::oid,NULL,fmt,edge_type,edge_property,vertex_property)
$$;

CREATE FUNCTION pgadj.create_graph_index(g text,v regclass,e regclass,fmt text,edge_type int,
    edge_property text,vertex_property text,node_include text[])
RETURNS jsonb LANGUAGE sql VOLATILE SET search_path=pg_catalog,pgadj AS $$
 SELECT pgadj._build(g,v::oid,e::oid,NULL,fmt,edge_type,edge_property,vertex_property,node_include)
$$;

CREATE FUNCTION pgadj.drop_graph_index(g text) RETURNS void
LANGUAGE plpgsql STRICT SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry;
BEGIN
 LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
 SELECT * INTO STRICT r FROM pgadj.registry WHERE name=g;
 PERFORM pgadj._lock_pair(r.v,r.e,'ACCESS EXCLUSIVE');
 PERFORM pgadj.graph_status(g);
 DELETE FROM pgadj.registry WHERE name=g;
 EXECUTE format('DROP TABLE %s,%s,%s',r.node::regclass,r.rxd::regclass,r.dense::regclass);
 EXECUTE format('DROP INDEX %s,%s',r.vi::regclass,r.ei::regclass);
 EXECUTE format('DROP TRIGGER pgadj_frozen ON %s',r.v::regclass);
 EXECUTE format('DROP TRIGGER pgadj_frozen ON %s',r.e::regclass);
END $$;
CREATE FUNCTION pgadj.rebuild_graph(g text,fmt text DEFAULT NULL) RETURNS jsonb
LANGUAGE plpgsql SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry;
BEGIN
 LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
 SELECT * INTO STRICT r FROM pgadj.registry WHERE name=g;
 PERFORM pgadj.drop_graph_index(g);
 IF r.layout>0 AND fmt='A' THEN RAISE EXCEPTION 'cannot discard the Node Store' USING ERRCODE='55000'; END IF;
 RETURN pgadj._build(g,r.v,r.e,r.graph_id,coalesce(fmt,(ARRAY['A','C32','W64'])[r.layout+1]),
     r.cover&65535,(SELECT attname::text FROM pg_attribute WHERE attrelid=r.e AND attnum=(r.cover>>16) AND attnum>0),
     (SELECT attname::text FROM pg_attribute WHERE attrelid=r.v AND attnum=r.vertex_attr AND attnum>0),r.node_include);
END $$;

-- Reject deletion of any live member, including indirect CASCADE targets.
CREATE FUNCTION pgadj._guard_drop() RETURNS event_trigger
LANGUAGE plpgsql SECURITY DEFINER SET search_path=pg_catalog AS $$
BEGIN
 IF to_regclass('pgadj.registry') IS NULL THEN RETURN; END IF;
 IF EXISTS (SELECT FROM pg_event_trigger_dropped_objects() x, pgadj.registry r
    WHERE (x.classid='pg_class'::regclass AND x.objid IN(r.v,r.e,r.vi,r.ei,r.node,r.rxd,r.dense))
      OR (x.classid='pg_trigger'::regclass AND
          (SELECT count(*) FROM pg_trigger t WHERE t.tgrelid IN (r.v,r.e) AND t.tgname='pgadj_frozen')<>2)) THEN
   RAISE EXCEPTION 'pgadj: drop the logical graph first' USING ERRCODE='55000';
 END IF;
END $$;
CREATE EVENT TRIGGER pgadj_drop_guard ON sql_drop EXECUTE FUNCTION pgadj._guard_drop();
CREATE FUNCTION pgadj._guard_ddl() RETURNS event_trigger
LANGUAGE plpgsql SECURITY DEFINER SET search_path=pg_catalog AS $$
DECLARE r pgadj.registry;
BEGIN
 FOR r IN SELECT * FROM pgadj.registry LOOP
   IF (SELECT count(*) FROM pg_trigger WHERE tgrelid IN(r.v,r.e) AND
        tgname='pgadj_frozen' AND tgenabled='A' AND tgfoid='pgadj._freeze()'::regprocedure AND tgtype=62)<>2
      OR (SELECT count(*) FROM pg_trigger WHERE tgrelid IN(r.node,r.rxd,r.dense) AND
         tgname='pgadj_no_truncate' AND tgenabled='A' AND tgfoid='pgadj._freeze()'::regprocedure AND tgtype=34)<>3
      OR EXISTS(SELECT FROM pg_class c WHERE c.oid IN(r.v,r.e) AND (c.relrowsecurity OR c.relispartition OR c.relhassubclass))
      OR pgadj._signature(r.v,r.e) IS DISTINCT FROM r.signature
      OR pgadj._files(r) IS DISTINCT FROM r.file_ids THEN
     RAISE EXCEPTION 'pgadj: coordinated graph DDL required' USING ERRCODE='55000';
   END IF;
 END LOOP;
END $$;
CREATE EVENT TRIGGER pgadj_ddl_guard ON ddl_command_end WHEN TAG IN ('ALTER TABLE','ALTER INDEX','ALTER TRIGGER','DROP TRIGGER','CREATE TRIGGER')
 EXECUTE FUNCTION pgadj._guard_ddl();
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA pgadj FROM PUBLIC;

CREATE FUNCTION pgadj._orphan_info(oid) RETURNS bigint[]
AS 'MODULE_PATHNAME','pgadj_orphan_info' LANGUAGE C STRICT;
CREATE FUNCTION pgadj._retire(oid,bigint,bigint,bigint,int) RETURNS void
AS 'MODULE_PATHNAME','pgadj_retire' LANGUAGE C STRICT;
-- Offline administrator only, with an explicit opt-in. Handles only complete
-- proof of the two matching binding pages and optional initialized stores.
CREATE FUNCTION pgadj.recover_unpublished(apply boolean DEFAULT false)
RETURNS TABLE (generation_id bigint, file_id oid, kind integer, scheduled boolean)
LANGUAGE plpgsql STRICT SET search_path=pg_catalog,pgadj AS $$
DECLARE item record; d oid; j int;
BEGIN
 IF NOT current_setting('is_superuser')::boolean OR pg_is_in_recovery() OR
   current_setting('transaction_isolation') <> 'read committed' OR
   current_setting('data_checksums')<>'on' THEN
   RAISE EXCEPTION 'offline recovery requires an administrator, primary and data checksums';
 END IF;
 SELECT oid INTO STRICT d FROM pg_database WHERE datname=current_database() AND dattablespace=1663;
 IF EXISTS(SELECT FROM pg_stat_activity WHERE datid=d AND backend_type='client backend' AND pid<>pg_backend_pid()) THEN
   RAISE EXCEPTION 'pgadj recovery requires an offline maintenance window' USING ERRCODE='55000';
 END IF;
 LOCK TABLE pgadj.registry IN ACCESS EXCLUSIVE MODE NOWAIT;
 LOCK TABLE pg_catalog.pg_class IN SHARE ROW EXCLUSIVE MODE NOWAIT;
 FOR item IN
   WITH names AS MATERIALIZED (
     SELECT f::oid AS file_id FROM pg_ls_dir('base/'||d) f WHERE f ~ '^[1-9][0-9]{0,9}$'
   ), meta AS MATERIALIZED (
     SELECT n.file_id,pgadj._orphan_info(n.file_id) m FROM names n
     WHERE pg_filenode_relation(0,n.file_id) IS NULL
   )
   SELECT m[1] AS gid,m[2] AS gen,m[3] AS tx,
          array_agg(m[4]::int ORDER BY m[4]) roles,
          array_agg(x.file_id ORDER BY m[4]) files
   FROM meta x WHERE m IS NOT NULL
     AND pg_xact_status(m[3]::text::xid8)='aborted'
     AND NOT EXISTS (SELECT FROM pgadj.registry r WHERE r.generation=m[2] OR x.file_id=ANY(r.file_ids))
   GROUP BY m[1],m[2],m[3]
   HAVING count(*)=count(distinct m[4]) AND bool_or(m[4]=4) AND bool_or(m[4]=5)
      AND min(m[5])=max(m[5]) AND (min(m[5])=0 OR count(*)=5)
 LOOP
   FOR j IN 1..array_length(item.roles,1) LOOP
     generation_id:=item.gen; file_id:=item.files[j]; kind:=item.roles[j]; scheduled:=apply;
     IF apply THEN PERFORM pgadj._retire(file_id,item.gid,generation_id,item.tx,kind); END IF;
     RETURN NEXT;
   END LOOP;
 END LOOP;
END $$;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA pgadj FROM PUBLIC;
CREATE FUNCTION pgadj.reach(g text,seeds bigint[],kind int,dir int,hops int,
 population int DEFAULT 0,degree_hint int DEFAULT 0,secondary_hint int DEFAULT 0)
RETURNS SETOF bigint AS 'MODULE_PATHNAME','pgadj_reach8' LANGUAGE C STABLE STRICT ROWS 1000;
CREATE FUNCTION pgadj.expand_many(g text,seeds bigint[],kind int,dir text,exact_tid boolean DEFAULT true)
RETURNS TABLE(src bigint,dst bigint,eid bigint,et tid)
AS 'MODULE_PATHNAME','pgadj_expand_many' LANGUAGE C STABLE STRICT ROWS 40;
CREATE FUNCTION pgadj.two_hop(g text,seed bigint,k1 int,d1 int,k2 int,d2 int,targets bigint[] DEFAULT NULL,
 project int DEFAULT 0,p1 int DEFAULT 0,cut1 bigint DEFAULT 0,p2 int DEFAULT 0,cut2 bigint DEFAULT 0)
RETURNS TABLE(mid bigint,eid bigint,endpoint bigint,eid2 bigint,stamp bigint,et1 tid,et2 tid,ts1 bigint)
AS 'MODULE_PATHNAME','pgadj_two_hop' LANGUAGE C STABLE ROWS 200;
CREATE FUNCTION pgadj.all_shortest(g text,start_vid bigint,end_vid bigint,kind int,dir text DEFAULT 'BOTH',hops int DEFAULT 64)
RETURNS SETOF bigint[] AS 'MODULE_PATHNAME','pgadj_all_shortest' LANGUAGE C STABLE STRICT ROWS 16;
CREATE FUNCTION pgadj.group_posts(g text,seeds bigint[],cutoff bigint,lo bigint,hi bigint,strategy int DEFAULT 0)
RETURNS TABLE(grp bigint,n bigint)
AS 'MODULE_PATHNAME','pgadj_group_posts' LANGUAGE C STABLE STRICT ROWS 2000;
CREATE FUNCTION pgadj.vertex_tid(g text,vid bigint) RETURNS tid
AS 'MODULE_PATHNAME','pgadj_vertex_tid' LANGUAGE C STABLE STRICT;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA pgadj FROM PUBLIC;

CREATE FUNCTION pgadj.group_selected(g text,persons bigint[],cutoff bigint,lo bigint,hi bigint,strategy int,forums bigint[])
RETURNS TABLE(grp bigint,n bigint)
AS 'MODULE_PATHNAME','pgadj_group_posts' LANGUAGE C STABLE STRICT ROWS 2000;
REVOKE ALL ON FUNCTION pgadj.group_selected(text,bigint[],bigint,bigint,bigint,int,bigint[]) FROM PUBLIC;

-- The C parser is the only source of logical trees for both binding profiles.
CREATE FUNCTION pgadj._cypher_ir(query text) RETURNS text
AS 'MODULE_PATHNAME','pgadj_cypher_ir'
LANGUAGE C STRICT STABLE PARALLEL RESTRICTED;
CREATE FUNCTION pgadj.cypher_ast(query text) RETURNS jsonb
AS 'MODULE_PATHNAME','pgadj_cypher_ast'
LANGUAGE C STRICT STABLE PARALLEL RESTRICTED;
REVOKE ALL ON FUNCTION pgadj._cypher_ir(text), pgadj.cypher_ast(text) FROM PUBLIC;

-- Native typed point queries. A model belongs to exactly one frozen graph.
-- Replacing a model is DELETE + INSERT, never an in-place change of meaning.
CREATE TABLE pgadj.vertex_model(
    graph_name text NOT NULL REFERENCES pgadj.registry(name) ON DELETE CASCADE,
    label text NOT NULL CHECK(label <> ''),
    label_ids integer[] NOT NULL,
    key_name text NOT NULL CHECK(key_name <> ''),
    properties text[] NOT NULL,
    columns_ text[] NOT NULL,
    model_id bigint GENERATED ALWAYS AS IDENTITY UNIQUE,
    PRIMARY KEY(graph_name,label),
    CHECK(cardinality(label_ids)>0 AND array_ndims(label_ids)=1
          AND array_position(label_ids,NULL) IS NULL AND 0 < ALL(label_ids)),
    CHECK(cardinality(properties)>0 AND cardinality(properties)=cardinality(columns_)
          AND array_ndims(properties)=1 AND array_ndims(columns_)=1
          AND array_position(properties,NULL) IS NULL AND array_position(columns_,NULL) IS NULL
          AND key_name=ANY(properties))
);
REVOKE ALL ON pgadj.vertex_model FROM PUBLIC;
CREATE TRIGGER pgadj_fixed_model BEFORE UPDATE ON pgadj.vertex_model
    FOR EACH ROW EXECUTE FUNCTION pgadj._freeze('vertex_model');
CREATE FUNCTION pgadj.cypher_native(g text, query text) RETURNS SETOF record
AS 'MODULE_PATHNAME','pgadj_native_marker' LANGUAGE C STABLE PARALLEL RESTRICTED;
CREATE FUNCTION pgadj.cypher_native(g text, query text, value anyelement) RETURNS SETOF record
AS 'MODULE_PATHNAME','pgadj_native_marker' LANGUAGE C STABLE PARALLEL RESTRICTED;
CREATE FUNCTION pgadj._check_model(model_id bigint) RETURNS boolean
AS 'MODULE_PATHNAME','pgadj_check_model' LANGUAGE C STRICT STABLE PARALLEL RESTRICTED;
REVOKE ALL ON FUNCTION pgadj.cypher_native(text,text),
    pgadj.cypher_native(text,text,anyelement), pgadj._check_model(bigint) FROM PUBLIC;

-- J6. Names are independent of the physical type numbers in the edge heap.
CREATE TABLE pgadj.edge_model (
    graph_name text NOT NULL REFERENCES pgadj.registry(name) ON DELETE CASCADE,
    label text NOT NULL CHECK(label<>''),
    type_id integer NOT NULL CHECK(type_id BETWEEN 1 AND 32767),
    source_label text NOT NULL,
    target_label text NOT NULL,
    property_name text NOT NULL DEFAULT '',
    model_id bigint GENERATED ALWAYS AS IDENTITY UNIQUE,
    PRIMARY KEY(graph_name,label), UNIQUE(graph_name,type_id)
);
REVOKE ALL ON pgadj.edge_model FROM PUBLIC;
CREATE TRIGGER pgadj_fixed_edge_model BEFORE UPDATE ON pgadj.edge_model
    FOR EACH ROW EXECUTE FUNCTION pgadj._freeze('edge_model');
CREATE FUNCTION pgadj._check_edge_model(model_id bigint) RETURNS boolean
AS 'MODULE_PATHNAME','pgadj_check_edge_model' LANGUAGE C STRICT STABLE PARALLEL RESTRICTED;
-- Planner marker only. No SQL-callable SRF or tuplestore fallback.
CREATE FUNCTION pgadj._expand_seed(bigint,bytea,internal) RETURNS SETOF record
AS 'MODULE_PATHNAME','pgadj_expand_marker' LANGUAGE C VOLATILE PARALLEL UNSAFE;
REVOKE ALL ON FUNCTION pgadj._expand_seed(bigint,bytea,internal),pgadj._check_edge_model(bigint) FROM PUBLIC;
-- J7. Schema descriptors are metadata only. No user SQL in a graph program.
ALTER TABLE pgadj.vertex_model ADD COLUMN filter_column text NOT NULL DEFAULT '',
    ADD COLUMN filter_value text NOT NULL DEFAULT '',
    ADD COLUMN list_fields text[] NOT NULL DEFAULT '{}';
ALTER TABLE pgadj.edge_model ADD COLUMN column_name text NOT NULL DEFAULT '';
ALTER TABLE pgadj.edge_model ADD COLUMN logical_type text NOT NULL DEFAULT '';
CREATE TYPE pgadj.text_int_text AS (first_ text, value_ bigint, last_ text);
CREATE FUNCTION pgadj.cypher_native(text,text,text[],bigint[],text[],text[]) RETURNS SETOF record
AS 'MODULE_PATHNAME','pgadj_expand_marker' LANGUAGE C VOLATILE PARALLEL UNSAFE;
REVOKE ALL ON FUNCTION pgadj.cypher_native(text,text,text[],bigint[],text[],text[]) FROM PUBLIC;

-- Atomic maintenance of a frozen graph, full rebuild under exclusive heap locks.
CREATE FUNCTION pgadj.apply_changes(
    g text, expected_generation bigint, vertex_rows regclass DEFAULT NULL,
    edge_rows regclass DEFAULT NULL, delete_vids bigint[] DEFAULT '{}',
    delete_eids bigint[] DEFAULT '{}')
RETURNS jsonb LANGUAGE plpgsql VOLATILE PARALLEL UNSAFE
SET search_path=pg_catalog,pgadj,pg_temp AS $$
DECLARE
    r pgadj.registry;
    vm pgadj.vertex_model[];
    em pgadj.edge_model[];
    src_table regclass;
    dst_table regclass;
    id_col text;
    cols text;
    setters text;
    result jsonb;
    dv bigint;
    de bigint;
    written bigint[]:=ARRAY[0,0]::bigint[];
    affected bigint;
    bad boolean;
BEGIN
    IF NOT current_setting('is_superuser')::boolean THEN
        RAISE EXCEPTION 'pgadj administrator required' USING ERRCODE='42501';
    END IF;
    IF current_setting('transaction_isolation') <> 'read committed' THEN
        RAISE EXCEPTION 'pgadj.apply_changes requires READ COMMITTED' USING ERRCODE='25000';
    END IF;
    IF expected_generation IS NULL OR g IS NULL OR delete_vids IS NULL OR delete_eids IS NULL
       OR coalesce(array_ndims(delete_vids),1)<>1 OR coalesce(array_ndims(delete_eids),1)<>1
       OR array_position(delete_vids,NULL) IS NOT NULL OR array_position(delete_eids,NULL) IS NOT NULL
       OR (vertex_rows IS NULL AND edge_rows IS NULL AND cardinality(delete_vids)+cardinality(delete_eids)=0) THEN
        RAISE EXCEPTION 'pgadj: invalid or empty change request' USING ERRCODE='22023';
    END IF;
    LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
    SELECT * INTO STRICT r FROM pgadj.registry WHERE name=g;
    IF r.generation <> expected_generation THEN
        RAISE EXCEPTION 'pgadj: stale graph generation' USING ERRCODE='40001';
    END IF;
    IF r.layout=0 THEN
        RAISE EXCEPTION 'pgadj: changes require a node store' USING ERRCODE='0A000';
    END IF;
    PERFORM pgadj._lock_pair(r.v,r.e,'ACCESS EXCLUSIVE');
    LOCK TABLE pgadj.vertex_model,pgadj.edge_model IN SHARE ROW EXCLUSIVE MODE;
    SELECT array_agg(m) INTO vm FROM pgadj.vertex_model m WHERE graph_name=g;
    SELECT array_agg(m) INTO em FROM pgadj.edge_model m WHERE graph_name=g;
    -- DDL, heap changes, bindings and model identities roll back together.
    PERFORM pgadj.drop_graph_index(g);
    EXECUTE format('DELETE FROM ONLY %s WHERE eid=ANY($1)',r.e::regclass) USING delete_eids;
    GET DIAGNOSTICS de=ROW_COUNT;
    EXECUTE format('DELETE FROM ONLY %s WHERE vid=ANY($1)',r.v::regclass) USING delete_vids;
    GET DIAGNOSTICS dv=ROW_COUNT;
    FOR i IN 1..2 LOOP
        src_table:=CASE i WHEN 1 THEN vertex_rows ELSE edge_rows END;
        CONTINUE WHEN src_table IS NULL;
        dst_table:=(CASE i WHEN 1 THEN r.v ELSE r.e END)::regclass;
        id_col:=CASE i WHEN 1 THEN 'vid' ELSE 'eid' END;
        IF NOT EXISTS (SELECT FROM pg_class WHERE oid=src_table AND relkind='r'
                       AND relpersistence='t' AND relnamespace=pg_my_temp_schema())
           OR EXISTS (SELECT FROM pg_attribute a WHERE a.attrelid=dst_table AND a.attnum>0
                      AND NOT a.attisdropped AND (a.attgenerated<>'' OR a.attidentity='a' OR
                      NOT EXISTS (SELECT FROM pg_attribute b WHERE b.attrelid=src_table AND
                         b.attnum>0 AND NOT b.attisdropped AND b.attname=a.attname
                         AND b.atttypid=a.atttypid AND b.atttypmod=a.atttypmod)))
           OR (SELECT count(*) FROM pg_attribute WHERE attrelid=src_table AND attnum>0 AND NOT attisdropped)
              <> (SELECT count(*) FROM pg_attribute WHERE attrelid=dst_table AND attnum>0 AND NOT attisdropped) THEN
            RAISE EXCEPTION 'pgadj: expected matching full rows from a session temporary table' USING ERRCODE='22023';
        END IF;
        SELECT string_agg(format('%I',attname),',' ORDER BY attnum),
               string_agg(format('%1$I=excluded.%1$I',attname),',' ORDER BY attnum)
                  FILTER (WHERE attname<>id_col)
          INTO cols,setters FROM pg_attribute WHERE attrelid=dst_table AND attnum>0 AND NOT attisdropped;
        EXECUTE format('SELECT EXISTS(SELECT FROM ONLY %s GROUP BY %I HAVING count(*)>1)',src_table,id_col)
          INTO bad;
        IF bad THEN RAISE EXCEPTION 'pgadj: duplicate change key' USING ERRCODE='21000'; END IF;
        EXECUTE format('INSERT INTO %s AS target (%s) SELECT %s FROM ONLY %s
                        ON CONFLICT (%I) DO UPDATE SET %s',dst_table,cols,cols,src_table,id_col,setters);
        GET DIAGNOSTICS affected=ROW_COUNT;
        written[i]:=affected;
    END LOOP;
    result:=pgadj._build(g,r.v,r.e,r.graph_id,(ARRAY['A','C32','W64'])[r.layout+1],
        r.cover&65535,(SELECT attname::text FROM pg_attribute WHERE attrelid=r.e AND attnum=(r.cover>>16) AND attnum>0),
        (SELECT attname::text FROM pg_attribute WHERE attrelid=r.v AND attnum=r.vertex_attr AND attnum>0),r.node_include);
    INSERT INTO pgadj.vertex_model OVERRIDING SYSTEM VALUE SELECT * FROM unnest(vm);
    INSERT INTO pgadj.edge_model OVERRIDING SYSTEM VALUE SELECT * FROM unnest(em);
    RETURN jsonb_build_object('graph',result,'vertices_written',written[1],'edges_written',written[2],
        'vertices_deleted',dv,'edges_deleted',de);
END $$;
REVOKE ALL ON FUNCTION pgadj.apply_changes(text,bigint,regclass,regclass,bigint[],bigint[]) FROM PUBLIC;

-- Scoped opt-in dynamic operations. Direct DML remains guarded.
CREATE FUNCTION pgadj.mutate(g text, action text, keys bigint[] DEFAULT NULL,
    prop text DEFAULT NULL, val text DEFAULT NULL, staging regclass DEFAULT NULL)
RETURNS jsonb AS 'MODULE_PATHNAME','pgadj_mutate'
LANGUAGE C VOLATILE PARALLEL UNSAFE SET search_path=pg_catalog,pgadj,pg_temp;
CREATE FUNCTION pgadj.detach_delete(g text, keys bigint[]) RETURNS jsonb
LANGUAGE plpgsql VOLATILE STRICT PARALLEL UNSAFE SET search_path=pg_catalog,pgadj AS $$
DECLARE ids bigint[]; e jsonb; v jsonb;
BEGIN
 IF NOT current_setting('is_superuser')::boolean OR current_setting('transaction_isolation')<>'read committed'
 THEN RAISE EXCEPTION 'pgadj: administrator and READ COMMITTED required' USING ERRCODE='25000'; END IF;
 PERFORM pg_advisory_xact_lock(1415009,hashtext(g));
 SELECT coalesce(array_agg(DISTINCT x.eid),'{}'::bigint[]) INTO ids
   FROM unnest(keys) AS k(vid) CROSS JOIN LATERAL pgadj.expand(g,k.vid,'BOTH') AS x;
 e:=pgadj.mutate(g,'edelete',ids);
 v:=pgadj.mutate(g,'vdelete',keys);
 RETURN jsonb_build_object('vertices',v,'edges',e);
END $$;

CREATE FUNCTION pgadj.reserve_vertices(g text, capacity bigint) RETURNS jsonb
LANGUAGE plpgsql VOLATILE STRICT PARALLEL UNSAFE SET search_path=pg_catalog,pgadj AS $$
DECLARE r pgadj.registry; vm pgadj.vertex_model[]; em pgadj.edge_model[]; result jsonb;
BEGIN
 IF NOT current_setting('is_superuser')::boolean OR current_setting('transaction_isolation')<>'read committed'
 THEN RAISE EXCEPTION 'pgadj: administrator and READ COMMITTED required' USING ERRCODE='25000'; END IF;
 PERFORM pg_advisory_xact_lock(1415009,hashtext(g));
 LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
 SELECT * INTO STRICT r FROM pgadj.registry WHERE name=g;
 PERFORM pgadj._lock_pair(r.v,r.e,'ACCESS EXCLUSIVE');
 LOCK TABLE pgadj.vertex_model,pgadj.edge_model IN SHARE ROW EXCLUSIVE MODE;
 SELECT array_agg(m) INTO vm FROM pgadj.vertex_model m WHERE graph_name=g;
 SELECT array_agg(m) INTO em FROM pgadj.edge_model m WHERE graph_name=g;
 PERFORM pgadj.drop_graph_index(g);
 result:=pgadj._build(g,r.v,r.e,r.graph_id,(ARRAY['A','C32','W64'])[r.layout+1],
        r.cover&65535,(SELECT attname::text FROM pg_attribute WHERE attrelid=r.e AND attnum=(r.cover>>16) AND attnum>0),
        (SELECT attname::text FROM pg_attribute WHERE attrelid=r.v AND attnum=r.vertex_attr AND attnum>0),
        r.node_include,greatest(r.maxvid,capacity));
 INSERT INTO pgadj.vertex_model OVERRIDING SYSTEM VALUE SELECT * FROM unnest(vm);
 INSERT INTO pgadj.edge_model OVERRIDING SYSTEM VALUE SELECT * FROM unnest(em);
 RETURN result;
END $$;
CREATE FUNCTION pgadj.compact(g text) RETURNS jsonb LANGUAGE sql VOLATILE STRICT PARALLEL UNSAFE
SET search_path=pg_catalog,pgadj AS $$ SELECT pgadj.reserve_vertices(g,0) $$;
REVOKE ALL ON FUNCTION pgadj.mutate(text,text,bigint[],text,text,regclass),
 pgadj.detach_delete(text,bigint[]),pgadj.reserve_vertices(text,bigint),pgadj.compact(text) FROM PUBLIC;

-- Add one typed, nullable Heap property. The existing DDL guard stays
-- enabled: pre-authorize precisely the expected pg_attribute signature.
-- No default, rewrite, relation replacement or implicit new cover.
CREATE FUNCTION pgadj.add_vertex_property(g text, model text, prop text, typ regtype)
RETURNS void LANGUAGE plpgsql VOLATILE STRICT PARALLEL UNSAFE
SET search_path=pg_catalog,pgadj AS $$
DECLARE
 r pgadj.registry;
 m pgadj.vertex_model;
 expected text;
BEGIN
 IF NOT current_setting('is_superuser')::boolean OR current_setting('transaction_isolation')<>'read committed'
 THEN RAISE EXCEPTION 'pgadj: administrator and READ COMMITTED required' USING ERRCODE='25000'; END IF;
 IF typ::oid NOT IN (20,23,25,16) OR prop='' OR octet_length(prop)>63 OR prop IN ('vid','label_id')
 THEN RAISE EXCEPTION 'pgadj: expected a new named text, bigint, integer or boolean property' USING ERRCODE='22023'; END IF;
 PERFORM pg_advisory_xact_lock(1415009,hashtext(g));
 LOCK TABLE pgadj.registry IN SHARE ROW EXCLUSIVE MODE;
 SELECT * INTO STRICT r FROM pgadj.registry WHERE name=g;
 PERFORM pgadj._lock_pair(r.v,r.e,'ACCESS EXCLUSIVE');
 PERFORM pgadj._bound(g);
 LOCK TABLE pgadj.vertex_model IN SHARE ROW EXCLUSIVE MODE;
 SELECT * INTO STRICT m FROM pgadj.vertex_model WHERE graph_name=g AND label=model;
 IF EXISTS (SELECT FROM pgadj.vertex_model WHERE graph_name=g AND prop=ANY(properties))
    OR EXISTS (SELECT FROM pg_attribute WHERE attrelid=r.v AND NOT attisdropped AND attname=prop)
 THEN RAISE EXCEPTION 'pgadj: duplicate property' USING ERRCODE='42701'; END IF;
 SELECT string_agg(concat_ws('/',attrelid,attnum,attname,atttypid,atttypmod,attnotnull,
                   attisdropped,attgenerated,attcollation),',' ORDER BY attrelid,attnum)
 INTO expected FROM (
    SELECT attrelid,attnum,attname,atttypid,atttypmod,attnotnull,attisdropped,attgenerated,attcollation
    FROM pg_attribute WHERE attrelid IN (r.v,r.e) AND attnum>0
    UNION ALL
    SELECT r.v,(c.relnatts+1)::int2,prop::name,typ::oid,-1,false,false,''::"char",t.typcollation
    FROM pg_class c,pg_type t WHERE c.oid=r.v AND t.oid=typ::oid
 ) a;
 UPDATE pgadj.registry SET signature=expected WHERE name=g;
 EXECUTE format('ALTER TABLE ONLY %s ADD COLUMN %I %s',r.v::regclass,prop,typ);
 IF pgadj._signature(r.v,r.e) IS DISTINCT FROM expected OR pgadj._files(r) IS DISTINCT FROM r.file_ids
 THEN RAISE EXCEPTION 'pgadj: property addition changed storage' USING ERRCODE='55000'; END IF;
 DELETE FROM pgadj.vertex_model WHERE graph_name=g AND label=model;
 m.properties:=array_append(m.properties,prop);
 m.columns_:=array_append(m.columns_,prop);
 INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
 VALUES (m.graph_name,m.label,m.label_ids,m.key_name,m.properties,m.columns_,m.filter_column,m.filter_value,m.list_fields);
END $$;
REVOKE ALL ON FUNCTION pgadj.add_vertex_property(text,text,text,regtype) FROM PUBLIC;

-- L4. A volatile, single-pull graph plan. JSONB is only a wire format
-- for the client parameter map and the returned projection.
CREATE FUNCTION pgadj.cypher_write(g text, query text, params jsonb DEFAULT '{}'::jsonb)
RETURNS TABLE(vertices_created bigint, edges_created bigint, vertices_deleted bigint,
              edges_deleted bigint, properties_set bigint, result jsonb)
AS 'MODULE_PATHNAME','pgadj_expand_marker' LANGUAGE C VOLATILE PARALLEL UNSAFE ROWS 1;
REVOKE ALL ON FUNCTION pgadj.cypher_write(text,text,jsonb) FROM PUBLIC;
CREATE TABLE pgadj.write_ids (
    generation bigint PRIMARY KEY REFERENCES pgadj.registry(generation) ON DELETE CASCADE,
    vid bigint NOT NULL, eid bigint NOT NULL
);
REVOKE ALL ON pgadj.write_ids FROM PUBLIC;

-- Only detached, immutable Dense leaves can enter this queue. Claiming and
-- retiring participate in the transaction publishing the new topology.
CREATE TABLE pgadj.retired_leaf (
    generation bigint NOT NULL REFERENCES pgadj.registry(generation) ON DELETE CASCADE,
    block bigint NOT NULL CHECK(block > 0),
    retired xid8 NOT NULL DEFAULT pg_current_xact_id(),
    PRIMARY KEY(generation,block)
);
CREATE INDEX retired_age ON pgadj.retired_leaf(generation,retired,block);
CREATE FUNCTION pgadj._past_horizon(xid8) RETURNS boolean
AS 'MODULE_PATHNAME','pgadj_past_horizon' LANGUAGE C STRICT VOLATILE PARALLEL UNSAFE;
REVOKE ALL ON pgadj.retired_leaf FROM PUBLIC;
REVOKE ALL ON FUNCTION pgadj._past_horizon(xid8) FROM PUBLIC;

-- Unlinked physical objects. The queue and published history share the
-- transaction; storage is reusable only after all older snapshots drain.
CREATE TABLE pgadj.retired_aux (
    generation bigint NOT NULL REFERENCES pgadj.registry(generation) ON DELETE CASCADE,
    kind integer NOT NULL, width integer NOT NULL CHECK(width >= 0),
    block bigint NOT NULL CHECK(block > 0), cell integer NOT NULL CHECK(cell >= 0),
    retired xid8 NOT NULL DEFAULT pg_current_xact_id(),
    PRIMARY KEY(generation,kind,block,cell)
);
CREATE INDEX retired_class ON pgadj.retired_aux(generation,kind,width,retired,block,cell);
REVOKE ALL ON pgadj.retired_aux FROM PUBLIC;

-- Unified native record interface. The planner replaces this marker with
-- GraphExpandPipeline, which classifies the parsed clauses at execution.
CREATE FUNCTION pgadj.cypher(g text, query text, params jsonb DEFAULT '{}'::jsonb)
RETURNS SETOF record AS 'MODULE_PATHNAME','pgadj_expand_marker'
LANGUAGE C VOLATILE PARALLEL UNSAFE;
REVOKE ALL ON FUNCTION pgadj.cypher(text,text,jsonb) FROM PUBLIC;

-- Snapshot values. Internal identifiers refer to the selected graph generation.
CREATE TYPE pgadj.vertex AS (vid bigint, labels text[], properties jsonb);
CREATE TYPE pgadj.relationship AS (
    eid bigint, src bigint, dst bigint, type text, properties jsonb
);
CREATE TYPE pgadj.path AS (vertices pgadj.vertex[], relationships pgadj.relationship[]);
