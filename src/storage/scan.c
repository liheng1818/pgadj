/* Typed SQL path. No per-edge JSON or full adjacency array. The SRF's
 * result tuplestore is managed by PostgreSQL and may spill at work_mem. */
#include "rxd.h"
#include "candidate.h"
#include "reach.h"
#include "expand.h"
#include "program.h"
#include "access/table.h"
#include "access/heapam.h"
#include "pgstat.h"
#include "access/xact.h"
#include "access/visibilitymap.h"
#include "storage/predicate.h"
#include "utils/guc.h"
#include "utils/array.h"
#include "utils/memutils.h"
#include "access/tableam.h"
#include "catalog/pg_am_d.h"
#include "executor/spi.h"
#include "funcapi.h"
#include "utils/builtins.h"
#include "utils/fmgrprotos.h"
#include "utils/lsyscache.h"
#include "utils/snapmgr.h"

typedef struct Reader {
    Relation node,vertex,edge;
    GraphHeader meta;
    Pool xd,ds;
    Stats stats;
    struct IndexFetchTableData *scan;
    TupleTableSlot *slot;
    AttrNumber keys[4],prop;
    HeapGate vertices,edges;
} Reader;

typedef struct Iter {
    Stream stream;
    Reader *reader;
    uint64 vid;
    int dir;
    Adj item;
    ItemPointerData visible;
    bool valid,prop_null;
    int64 value;
} Iter;

static Stats last;
static const char *method;
static bool spilled;
static int64 space_used;
static bool enable_vm;
extern bool pgadj_rxd_diagnostics;
static uint64 vertex_hits,vertex_fetches,edge_hits,vertex_fetch_inits,vertex_inline;
static const char *visibility;

extern void pgadj_point_init(void);

void
_PG_init(void)
{
    static const struct config_enum_entry options[]={
        {"classic",0,false},{"paired",1,false},{"direct",2,false},{NULL,0,false}};
    pgadj_candidate_init();
    pgadj_reach_init();
    pgadj_point_init();
    pgadj_expand_init();
    pgadj_program_init();
    DefineCustomEnumVariable("pgadj.dense_layout","Dense storage for newly built graphs.",
                             NULL,&dense_layout,0,options,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.rxd_diagnostics",
        "Sample unavailable RXD hints with an additional query on probe failure.",
        NULL,&pgadj_rxd_diagnostics,false,PGC_SUSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_vm",
        "Use per-heap visibility maps for topology on a frozen graph.",
        NULL,&enable_vm,false,PGC_USERSET,0,NULL,NULL,NULL);
}

/* This is valid ONLY for a frozen, verified generation. AccessShareLock
 * prevents replacement, the ALWAYS guards forbid DML, and build validates
 * both endpoints. HOT cannot change the registered graph keys. The VM
 * certifies visibility, never the physical CTID of the latest HOT member.
 * Dynamic generations require their own TID lifetime and publication proof. */
bool
graph_vm_block(HeapGate *g,BlockNumber blk)
{
    if(blk>=g->blocks) GUARD_ERROR("root outside heap");
    if(g->enabled && VM_ALL_VISIBLE(g->heap,blk,&g->vm)){
        PredicateLockPage(g->heap,blk,GetActiveSnapshot());
        g->hits++;
        return true;
    }
    g->fetches++;
    return false;
}

static inline bool
graph_vm_hit(HeapGate *g,const ItemPointerData *tid)
{
    return graph_vm_block(g,ItemPointerGetBlockNumber(tid));
}

static inline bool
edge_visible(HeapGate *g,LiveMap *map,const ItemPointerData *tid)
{
    return visible_block(g,map,ItemPointerGetBlockNumber(tid));
}

static void bind_reader(Reader *,Datum *,bool);

static void
open_reader(Reader *r,Datum name,bool topology)
{
    Oid arg=TEXTOID;
    Datum cols[11];
    int i;
    Snapshot snap=GetActiveSnapshot();
    admin_only();
    method=NULL;
    if(!snap || snap->snapshot_type!=SNAPSHOT_MVCC || snap->takenDuringRecovery ||
       IsolationIsSerializable())
        ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                       errmsg("pgadj: frozen traversal requires a primary, non-serializable MVCC snapshot")));
    if(SPI_connect()!=SPI_OK_CONNECT) elog(ERROR,"cannot enter SPI");
    if(SPI_execute_with_args("SELECT node,graph_id,generation,v,e,layout,maxvid,rxd,dense,cover,vertex_attr "
                             "FROM pgadj._bound($1)",1,&arg,&name,NULL,false,1)!=SPI_OK_SELECT ||
       SPI_processed!=1) GUARD_ERROR("graph not found");
    for(i=0;i<11;i++){
        bool null;
        cols[i]=SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,i+1,&null);
        if(null) GUARD_ERROR("incomplete graph binding");
    }
    /* _bound is VOLATILE and can see a newer generation than this SQL
     * statement under READ COMMITTED. Its locks are held until xact end.
     * Require that the selected generation is visible under the caller's
     * original snapshot too. Never return a partial graph on mismatch. */
    {
        Oid types[]={TEXTOID,INT8OID,INT8OID,OIDOID,OIDOID,OIDOID,OIDOID,OIDOID};
        Datum keys[]={name,cols[1],cols[2],cols[3],cols[4],cols[0],cols[7],cols[8]};
        if(SPI_execute_with_args("SELECT 1 FROM pgadj.registry WHERE name=$1 "
                "AND graph_id=$2 AND generation=$3 AND v=$4 AND e=$5 "
                "AND node=$6 AND rxd=$7 AND dense=$8 AND state='FROZEN_D'",
                lengthof(types),types,keys,NULL,true,1)!=SPI_OK_SELECT || SPI_processed!=1)
            GUARD_ERROR("frozen generation is not visible to this statement");
    }
    SPI_finish();
    bind_reader(r,cols,topology);
}

static void
bind_reader(Reader *r,Datum *cols,bool topology)
{
    const char *keys[]={"src","dst","eid","type_id"};
    int i;
    r->node=open_part(DatumGetObjectId(cols[0]),NODE,AccessShareLock);
    r->meta=check_page(r->node,0,DatumGetInt64(cols[1]),DatumGetInt64(cols[2]),NODE,InvalidOid);
    if(!r->meta.flags || r->meta.vertex_attr!=DatumGetInt32(cols[10]) || coverage(&r->meta)!=DatumGetInt32(cols[9]) || r->meta.flags!=DatumGetInt32(cols[5]) ||
       r->meta.nentries!=DatumGetObjectId(cols[3]) || r->meta.marker!=DatumGetInt64(cols[6]) ||
       RelationGetNumberOfBlocks(r->node)-1!=node_last(r->meta.flags,r->meta.marker))
        GUARD_ERROR("invalid or incomplete Node Store");
    pool_open(&r->xd,DatumGetObjectId(cols[7]),RXD,&r->meta,false);
    pool_open(&r->ds,DatumGetObjectId(cols[8]),DENSE,&r->meta,false);
    r->vertex=table_open(DatumGetObjectId(cols[3]),AccessShareLock);
    r->edge=table_open(DatumGetObjectId(cols[4]),AccessShareLock);
    if(r->vertex->rd_rel->relam!=HEAP_TABLE_AM_OID || r->edge->rd_rel->relam!=HEAP_TABLE_AM_OID)
        GUARD_ERROR("expected heap tables");
    for(i=0;i<4;i++){
        AttrNumber a=get_attnum(RelationGetRelid(r->edge),keys[i]);
        if(a<=0 || TupleDescAttr(RelationGetDescr(r->edge),a-1)->atttypid!=(i==3 ? INT4OID : INT8OID))
            GUARD_ERROR("wrong edge key");
        r->keys[i]=a;
    }
    if(r->vertex->rd_rel->relrowsecurity || r->edge->rd_rel->relrowsecurity)
        GUARD_ERROR("RLS is not supported for frozen traversal");
    r->vertices=(HeapGate){.heap=r->vertex,.node=r->node,.fetch_owner=CurrentMemoryContext,.blocks=RelationGetNumberOfBlocks(r->vertex),
                          .vm=InvalidBuffer,.enabled=topology && enable_vm};
    r->edges=(HeapGate){.heap=r->edge,.blocks=RelationGetNumberOfBlocks(r->edge),
                       .vm=InvalidBuffer,.enabled=topology && enable_vm};
    visibility=!topology ? "exact" : enable_vm ? "vm" : "heap";
    r->scan=table_index_fetch_begin(r->edge);
    r->slot=table_slot_create(r->edge,NULL);
}

static void
close_reader(Reader *r,const char *mode,Tuplestorestate *store)
{
    char *kind;
    if(BufferIsValid(r->vertices.vm)) ReleaseBuffer(r->vertices.vm);
    if(BufferIsValid(r->edges.vm)) ReleaseBuffer(r->edges.vm);
    vertex_fetch_inits=r->vertices.fetch_inits;
    vertex_inline=r->vertices.inline_hits;
    if(r->vertices.inline_prop && r->stats.rows>vertex_inline)
        r->stats.direct_rows=r->stats.rows-vertex_inline;
    if(r->vertices.vscan){
        ExecDropSingleTupleTableSlot(r->vertices.vslot);
        table_index_fetch_end(r->vertices.vscan);
    }
    vertex_hits=r->vertices.hits;
    vertex_fetches=r->vertices.fetches;
    edge_hits=r->edges.hits;
    Assert(r->edges.fetches==r->stats.checks);
    ExecDropSingleTupleTableSlot(r->slot);
    table_index_fetch_end(r->scan);
    table_close(r->edge,NoLock);
    table_close(r->vertex,NoLock);
    relation_close(r->ds.r,NoLock);
    relation_close(r->xd.r,NoLock);
    relation_close(r->node,NoLock);
    last=r->stats;
    method=r->prop && strcmp(mode,"expand_project") ? "edge_property" : mode;
    spilled=store && !tuplestore_in_memory(store);
    space_used=0;
    if(store) tuplestore_get_stats(store,&kind,&space_used);
}

static Iter *
iterator(Reader *r,int64 vid,int type,int dir)
{
    Iter *it=palloc0(sizeof(Iter));
    Route route={0};
    it->vid=vid;
    it->dir=dir;
    it->reader=r;
    r->stats.filter_type=type;
    r->stats.filter_dir=dir;
    (void)lookup_route(r->node,&r->meta,&r->vertices,vid,&route);
    stream_init(&it->stream,&r->xd,&r->ds,vid,&route,type,dir,&r->stats);
    return it;
}

/* All paths, including batched BFS, use identical heap and key checks
 * when the individual edge VM decision misses. */
static void
edge_fetch(Iter *it,const Adj *a)
{
    Reader *r=it->reader;
    bool again=false,dead=false;
    ItemPointerData tid=a->root;
    uint64 expect[4]={it->vid,a->neighbor,a->eid,a->td>>1};
    int i;
    if(a->td&1){
        expect[0]=a->neighbor;
        expect[1]=it->vid;
    }
    table_index_fetch_reset(r->scan);
    if(!table_index_fetch_tuple(r->scan,&tid,GetActiveSnapshot(),r->slot,&again,&dead) || again || dead)
        GUARD_ERROR("edge root not uniquely visible");
    it->visible=r->slot->tts_tid;
    for(i=0;i<4;i++){
        bool null;
        Datum d=slot_getattr(r->slot,r->keys[i],&null);
        if(null || (i==3 ? DatumGetInt32(d) : DatumGetInt64(d))!=expect[i])
            GUARD_ERROR("edge root key mismatch");
    }
    if(r->prop){
        Datum d=slot_getattr(r->slot,r->prop,&it->prop_null);
        it->value=it->prop_null ? 0 : DatumGetInt64(d);
    }
    ExecClearTuple(r->slot);
    r->stats.checks++;
}

static inline void edge_value(Iter *,const Adj *,LiveMap *);

static bool
advance(Iter *it)
{
    Reader *r=it->reader;
    Adj *a=&it->item;
    while(stream_next(&it->stream,a)){
        if(((r->stats.checks+r->edges.hits)&1023)==0) CHECK_FOR_INTERRUPTS();
        if((a->td&1) && it->dir==2 && it->vid==a->neighbor) continue;
        if(r->prop)
            edge_value(it,a,NULL);
        else if(graph_vm_hit(&r->edges,&a->root))
            ItemPointerSetInvalid(&it->visible);
        else
            edge_fetch(it,a);
        it->valid=true;
        return true;
    }
    it->valid=false;
    return false;
}

/* Only the frozen binding can prove that the payload belongs to this
 * root. A VM miss, a different type or an escape takes exactly one
 * snapshot-aware heap path, projecting from the already verified slot. */
static void
require_property(Reader *r)
{
    AttrNumber a=coverage(&r->meta)>>16;
    if(!a || a>RelationGetDescr(r->edge)->natts ||
       TupleDescAttr(RelationGetDescr(r->edge),a-1)->attisdropped ||
       TupleDescAttr(RelationGetDescr(r->edge),a-1)->atttypid!=INT8OID)
        GUARD_ERROR("no bigint property bound to graph");
    r->prop=a;
    r->stats.project=true;
    r->vertices.projection=&r->stats;
}

static inline void
edge_value(Iter *it,const Adj *a,LiveMap *map)
{
    Reader *r=it->reader;
    if(a->prop==PROP_ESCAPE || !covered(&r->meta,a->td))
        r->edges.fetches++;
    else if(map ? edge_visible(&r->edges,map,&a->root) : graph_vm_hit(&r->edges,&a->root)){
        it->value=a->prop;
        it->prop_null=false;
        return;
    }
    edge_fetch(it,a);
}

static int
direction(text *value)
{
    char *d=text_to_cstring(value);
    if(!strcmp(d,"OUT")) return 0;
    if(!strcmp(d,"IN")) return 1;
    if(!strcmp(d,"BOTH")) return 2;
    ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: invalid direction")));
    return 0;
}

static int
reltype(FunctionCallInfo fcinfo,int arg)
{
    if(PG_ARGISNULL(arg)) return 0;
    if(PG_GETARG_INT32(arg)<1 || PG_GETARG_INT32(arg)>32767)
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: invalid relationship type")));
    return PG_GETARG_INT32(arg);
}

static Datum
expand(FunctionCallInfo fcinfo,bool into,bool exists,bool topology,bool count,bool property)
{
    Reader r={0};
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    Datum dirs[]={CStringGetTextDatum("OUT"),CStringGetTextDatum("IN")};
    int di=into ? 3 : 2;
    int dir,type;
    Iter *it;
    if(PG_ARGISNULL(0) || PG_ARGISNULL(1) || PG_ARGISNULL(di) || (into && PG_ARGISNULL(2)))
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: null expansion key")));
    type=reltype(fcinfo,di+1);
    dir=direction(PG_GETARG_TEXT_PP(di));
    if(!exists && !count) InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),topology);
    if(property) require_property(&r);
    it=iterator(&r,PG_GETARG_INT64(1),type,dir);
    if(into){
        int64 target=PG_GETARG_INT64(2);
        (void)node_last(r.meta.flags,target);
        if(!target) GUARD_ERROR("zero target");
        stream_rewind(&it->stream,target);
    }
    while(advance(it)){
        Adj *a=&it->item;
        bool null[6]={false};
        Datum d[6]={Int64GetDatum(a->neighbor),Int64GetDatum(a->eid),
                    Int32GetDatum(a->td>>1),dirs[a->td&1],
                    PointerGetDatum(&a->root),PointerGetDatum(&it->visible)};
        r.stats.rows++;
        if(exists) break;
        if(count) continue;
        /* walk has exactly the first four columns. Its descriptor never
         * exposes an unverified root/visible TID. */
        if(property){
            d[4]=Int64GetDatum(it->value);
            null[4]=it->prop_null;
        }
        if(rs->setDesc->natts!=(property ? 5 : topology ? 4 : 6)) GUARD_ERROR("wrong traversal row type");
        tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
    }
    stream_free(&it->stream);
    close_reader(&r,exists ? "exists" : count ? "degree" : into ? "into" : "all",
                 (exists || count) ? NULL : rs->setResult);
    if(count) PG_RETURN_INT64(r.stats.rows);
    if(exists) PG_RETURN_BOOL(r.stats.rows>0);
    PG_RETURN_NULL();
}

PG_FUNCTION_INFO_V1(pgadj_expand);
Datum pgadj_expand(PG_FUNCTION_ARGS){return expand(fcinfo,false,false,false,false,false);}
PG_FUNCTION_INFO_V1(pgadj_expand_into);
Datum pgadj_expand_into(PG_FUNCTION_ARGS){return expand(fcinfo,true,false,false,false,false);}
PG_FUNCTION_INFO_V1(pgadj_has_edge);
Datum pgadj_has_edge(PG_FUNCTION_ARGS){return expand(fcinfo,true,true,true,false,false);}
PG_FUNCTION_INFO_V1(pgadj_walk);
Datum pgadj_walk(PG_FUNCTION_ARGS){return expand(fcinfo,false,false,true,false,false);}
PG_FUNCTION_INFO_V1(pgadj_walk_into);
Datum pgadj_walk_into(PG_FUNCTION_ARGS){return expand(fcinfo,true,false,true,false,false);}
PG_FUNCTION_INFO_V1(pgadj_walk_property);
Datum pgadj_walk_property(PG_FUNCTION_ARGS){return expand(fcinfo,false,false,true,false,true);}
PG_FUNCTION_INFO_V1(pgadj_walk_property_into);
Datum pgadj_walk_property_into(PG_FUNCTION_ARGS){return expand(fcinfo,true,false,true,false,true);}
PG_FUNCTION_INFO_V1(pgadj_degree);
Datum pgadj_degree(PG_FUNCTION_ARGS){return expand(fcinfo,false,false,true,true,false);}

static uint64
physical(Iter *it)
{
    Stream *s=&it->stream;
    return s->ns+(s->ng ? s->groups[0].count : 0);
}

/* Both streams have exactly one type and direction. Consume complete runs of
 * parallel edges after heap visibility checks. Return multiplicities on both
 * sides; their product gives the corresponding bag-join multiplicity. */
static uint64
consume(Iter *it)
{
    uint64 key=it->item.neighbor,n=1;
    while(advance(it) && it->item.neighbor==key) n++;
    return n;
}

PG_FUNCTION_INFO_V1(pgadj_common);
Datum pgadj_common(PG_FUNCTION_ARGS)
{
    Reader r={0};
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    int type=reltype(fcinfo,3),dir=direction(PG_GETARG_TEXT_PP(4));
    const char *policy=text_to_cstring(PG_GETARG_TEXT_PP(5));
    Iter *a,*b;
    bool swapped=false,use_seek;
    if(dir==2 || (strcmp(policy,"merge") && strcmp(policy,"seek") && strcmp(policy,"auto")))
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: common requires IN or OUT and auto, merge or seek")));
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    a=iterator(&r,PG_GETARG_INT64(1),type,dir);
    b=iterator(&r,PG_GETARG_INT64(2),type,dir);
    if(physical(a)>physical(b)){
        Iter *tmp=b;
        b=a;
        a=tmp;
        swapped=true;
    }
    use_seek=!strcmp(policy,"seek") || (!strcmp(policy,"auto") &&
             physical(a) && physical(b)/physical(a)>=LEAF_CAP(r.meta.flags));
    if(advance(a) && !use_seek) advance(b);
    while(a->valid){
        uint64 key=a->item.neighbor,na,nb;
        bool null[3]={false};
        Datum d[3];
        if(use_seek){
            stream_rewind(&b->stream,key);
            advance(b);
        }else{
            while(b->valid && b->item.neighbor<key) advance(b);
            if(!b->valid) break;
        }
        na=consume(a);
        if(!b->valid || b->item.neighbor!=key) continue;
        nb=consume(b);
        d[0]=Int64GetDatum(key);
        d[1]=Int64GetDatum(swapped ? nb : na);
        d[2]=Int64GetDatum(swapped ? na : nb);
        tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
        r.stats.rows++;
    }
    stream_free(&a->stream);
    stream_free(&b->stream);
    close_reader(&r,use_seek ? "seek" : "merge",rs->setResult);
    PG_RETURN_NULL();
}

static AttrNumber
vertex_column(Reader *r,text *requested)
{
    AttrNumber att=r->meta.vertex_attr;
    if(requested){
        char *name=text_to_cstring(requested);
        if(strlen(name)>=NAMEDATALEN || !strcmp(name,"vid"))
            GUARD_ERROR("invalid vertex property");
        att=get_attnum(RelationGetRelid(r->vertex),name);
    }
    if(att<=0 || att>RelationGetDescr(r->vertex)->natts ||
       TupleDescAttr(RelationGetDescr(r->vertex),att-1)->attisdropped ||
       TupleDescAttr(RelationGetDescr(r->vertex),att-1)->attgenerated=='v' ||
       TupleDescAttr(RelationGetDescr(r->vertex),att-1)->atttypid!=INT8OID)
        GUARD_ERROR("expected a stored bigint vertex property");
    return att;
}

static AttrNumber
text_column(Reader *r,text *requested)
{
    char *name=text_to_cstring(requested);
    AttrNumber att;
    Form_pg_attribute attr;
    if(strlen(name)>=NAMEDATALEN) GUARD_ERROR("invalid vertex column name");
    att=get_attnum(RelationGetRelid(r->vertex),name);
    if(att<=0) GUARD_ERROR("missing vertex text column");
    attr=TupleDescAttr(RelationGetDescr(r->vertex),att-1);
    if(attr->attisdropped || attr->attgenerated=='v' ||
       (attr->atttypid!=TEXTOID && attr->atttypid!=VARCHAROID))
        GUARD_ERROR("expected a stored text or varchar vertex column");
    return att;
}

typedef enum FetchMode { FETCH_AUTO, FETCH_DIRECT, FETCH_BATCH } FetchMode;
typedef struct EdgeRef {
    uint64 src,eid;
    int32 kind;
    int64 value;
    bool isnull;
} EdgeRef;

typedef struct Projection {
    EdgeRef *edges;
    AttrNumber col[2],number;
    FetchMode mode;
    bool inline_only,narrow;
} Projection;

/* A zero pointer encodes SQL NULL for varlena only. */
typedef struct ProjectedRow {
    Datum pair[2];
    VertexValue number;
    uint32 next;
    bool ready;
} ProjectedRow;

static FetchMode
fetch_mode(text *arg)
{
    char *name=text_to_cstring(arg);
    if(!strcmp(name,"auto")) return FETCH_AUTO;
    if(!strcmp(name,"direct")) return FETCH_DIRECT;
    if(!strcmp(name,"batch")) return FETCH_BATCH;
    GUARD_ERROR("invalid property fetch mode");
    pg_unreachable();
}

/* The bound inline value is useful only if it covers the whole projection.
 * If one column needs the heap, read the other fields from the same version. */
static void
plan_projection(Reader *r,FunctionCallInfo fcinfo,int first,Projection *p)
{
    int a;
    if(PG_ARGISNULL(first+3)) GUARD_ERROR("null property fetch mode");
    p->mode=fetch_mode(PG_GETARG_TEXT_PP(first+3));
    if(!PG_ARGISNULL(first)) p->number=vertex_column(r,PG_GETARG_TEXT_PP(first));
    for(a=0;a<2;a++)
        if(!PG_ARGISNULL(first+1+a)) p->col[a]=text_column(r,PG_GETARG_TEXT_PP(first+1+a));
    if(!p->number && !p->col[0] && !p->col[1]) GUARD_ERROR("empty vertex projection");
    p->inline_only=p->mode==FETCH_AUTO && r->vertices.enabled &&
                   p->number && p->number==r->meta.vertex_attr && !p->col[0] && !p->col[1];
}

/* Cost in page-pin equivalents. Count actual distinct pages while building
 * the buckets. Reserve a setup cost plus a per-row copy/reorder cost. */
static bool
prefer_batch(unsigned rows,unsigned pages)
{
    return rows>=32 && rows-pages>12+rows/4;
}

static void
put_projection(Reader *r,ReturnSetInfo *rs,Projection *p,unsigned pos,
               uint64 vid,int depth,ProjectedRow *v)
{
    Datum d[]={Int64GetDatum(vid),Int32GetDatum(depth),v->pair[0],v->pair[1],
               Int64GetDatum(v->number.value)};
    bool null[]={false,false,!d[2],!d[3],v->number.isnull};
    if(p->narrow){
        d[2]=d[4];
        null[2]=null[4];
        tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
    }else if(p->edges){
        EdgeRef *e=p->edges+pos;
        Datum ed[]={Int64GetDatum(e->src),Int64GetDatum(vid),Int64GetDatum(e->eid),
                    Int32GetDatum(e->kind),Int64GetDatum(e->value),d[4],d[2],d[3]};
        bool en[]={false,false,false,false,e->isnull,null[4],null[2],null[3]};
        tuplestore_putvalues(rs->setResult,rs->setDesc,ed,en);
    }else tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
    if(p->col[0] || p->col[1]) r->stats.text_rows++;
    r->stats.rows++;
}

/* The tail belongs to a single generation and always covers an entire
 * output row or none of it. A missing field never yields a partial value. */
static inline bool
tail_matches(const char *q,const Projection *p)
{
    unsigned tag=g16(q);
    int i;
    if(!tag || p->mode!=FETCH_AUTO ||
       (p->number && p->number!=(int)(tag&0x3fff))) return false;
    for(i=0;i<2;i++){
        int attr=p->col[i];
        if(!attr) continue;
        if(attr==g16(q+2)){
            if((unsigned char)q[6]==254) return false;
        }else if(attr==g16(q+4)){
            if((unsigned char)q[7]==254) return false;
        }else return false;
    }
    return true;
}

static bool
emit_tail(Reader *r,ReturnSetInfo *rs,const VertexRoot *root,uint64 vid,int depth,
          Projection *p,unsigned pos)
{
    const char *q=root->tail;
    ProjectedRow v={0};
    union { uint64 align; char data[VARHDRSZ+32]; } buf[2];
    int i;
    HeapGate *g=&r->vertices;
    if(!g->enabled || !tail_matches(q,p)) return false;
    if(!invalidated(root->tid) && !visible_block(g,&g->vertex_map,ItemPointerGetBlockNumber(&root->tid))){
        /* Direct fetch accounts for its own heap access. */
        g->fetches--;
        return false;
    }
    v.number.isnull=!p->number || (g16(q)&0x8000);
    if(!v.number.isnull) memcpy(&v.number.value,q+8,8);
    for(i=0;i<2;i++){
        unsigned off,len;
        if(!p->col[i]) continue;
        off=p->col[i]==g16(q+2)?0:1;
        len=(unsigned char)q[6+off];
        if(len==255) continue;
        SET_VARSIZE(buf[i].data,VARHDRSZ+len);
        memcpy(buf[i].data+VARHDRSZ,q+16+(off && (unsigned char)q[6]<254?(unsigned char)q[6]:0),len);
        v.pair[i]=PointerGetDatum(buf[i].data);
    }
    put_projection(r,rs,p,pos,vid,depth,&v);
    g->inline_hits++;
    return true;
}

static void
emit_direct(Reader *r,ReturnSetInfo *rs,VertexRoot root,uint64 vid,int depth,
            Projection *p,unsigned pos)
{
    TupleTableSlot *slot;
    ProjectedRow v={0};
    int a;
    if(!invalidated(root.tid) && ItemPointerGetBlockNumber(&root.tid)>=r->vertices.blocks)
        GUARD_ERROR("root outside heap");
    if(emit_tail(r,rs,&root,vid,depth,p,pos)) return;
    slot=fetch_vertex_slot(&r->vertices,root.tid,vid,root.label);
    for(a=0;a<2;a++){
        if(p->col[a]){
            bool null;
            Datum d=slot_getattr(slot,p->col[a],&null);
            if(!null) v.pair[a]=d;
        }
    }
    v.number.isnull=true;
    if(p->number){
        Datum d=slot_getattr(slot,p->number,&v.number.isnull);
        if(!v.number.isnull) v.number.value=DatumGetInt64(d);
    }
    put_projection(r,rs,p,pos,vid,depth,&v);
    ExecClearTuple(slot);
    r->vertices.fetches++;
    r->stats.direct_rows++;
}

/* Group by the heap block in the actual NODE TID, independently of VID
 * order or NODE page number. One pin and content lock per touched group.
 * PG18's heap HOT search evaluates visibility for every individual root.
 * There are no TOAST reads, output operations or nested pins for another
 * vertex while holding the page lock. */
static bool
emit_heap_layer(Reader *r,ReturnSetInfo *rs,const uint64 *ids,unsigned n,int depth,
                Projection *p,Size budget)
{
    HeapGate *g=&r->vertices;
    Relation h=g->heap;
    TupleDesc desc=RelationGetDescr(h);
    Snapshot snap=GetActiveSnapshot();
    const unsigned cap=Min(n,8192U);
    Size fixed=((Size)g->blocks+cap)*sizeof(uint32)+cap*sizeof(ProjectedRow);
    Size space;
    uint32 *heads,*touched;
    ProjectedRow *row;
    char *arena;
    unsigned base;
    /* Missing attributes may have a value outside the physical tuple,
     * so the per-row BLCKSZ bound below need not apply to those columns. */
    if(g->blocks>cap*32U || fixed+2*BLCKSZ>budget ||
       (p->col[0] && TupleDescAttr(desc,p->col[0]-1)->atthasmissing) ||
       (p->col[1] && TupleDescAttr(desc,p->col[1]-1)->atthasmissing)) return false;
    vertex_keys(g);
    space=Min(budget-fixed,(Size)cap*96+2*BLCKSZ);
    heads=palloc0(((Size)g->blocks+cap)*sizeof(uint32));
    touched=heads+g->blocks;
    row=palloc(cap*sizeof(ProjectedRow));
    arena=palloc(space);
    for(base=0;base<n;base+=cap){
        unsigned i,k,nt=0,miss=0,len=Min(n-base,cap);
        Size used=0;
        const VertexRoot *roots=g->layer_roots+base;
        for(i=0;i<len;i++){
            BlockNumber blk=ItemPointerGetBlockNumber(&roots[i].tid);
            row[i].ready=false;
            /* A tagged candidate can be invisible to this snapshot. Put
             * it through the direct resolver in the output pass. */
            if(invalidated(roots[i].tid)) continue;
            if(blk>=g->blocks) GUARD_ERROR("root outside heap");
            if(g->enabled && tail_matches(roots[i].tail,p)) continue;
            miss++;
            if(!heads[blk]) touched[nt++]=blk;
            row[i].next=heads[blk];
            heads[blk]=i+1;
        }
        r->stats.decision_rows+=miss;
        r->stats.decision_pages+=nt;
        if(p->mode==FETCH_AUTO && !prefer_batch(miss,nt)){
            r->stats.sparse_chunks++;
            for(k=0;k<nt;k++) heads[touched[k]]=0;
            for(i=0;i<len;i++){
                if(!(i%256)) CHECK_FOR_INTERRUPTS();
                emit_direct(r,rs,roots[i],ids[base+i],depth,p,base+i);
            }
            continue;
        }
        r->stats.heap_batches++;
        for(k=0;k<nt;k++){
            BlockNumber blk=touched[k];
            uint32 j=heads[blk];
            Buffer buf;
            heads[blk]=0;
            CHECK_FOR_INTERRUPTS();
            /* If unusually wide values filled the scratch space, finish
             * all outstanding rows by direct TID. No root is fetched twice. */
            if(space-used<2*BLCKSZ) continue;
            buf=ReadBuffer(h,blk);
            LockBuffer(buf,BUFFER_LOCK_SHARE);
            r->stats.heap_groups++;
            for(;j && space-used>=2*BLCKSZ;j=row[j-1].next){
                ProjectedRow *dest=row+j-1;
                ItemPointerData tid=roots[j-1].tid;
                HeapTupleData tuple={.t_tableOid=RelationGetRelid(h)};
                bool null;
                Datum d;
                int a;
                if(!heap_hot_search_buffer(&tid,h,buf,snap,&tuple,NULL,true))
                    GUARD_ERROR("vertex root is not visible in snapshot");
                pgstat_count_heap_fetch(h);
                d=heap_getattr(&tuple,g->vid_att,desc,&null);
                if(null || DatumGetInt64(d)!=ids[base+j-1])
                    GUARD_ERROR("root points to a different heap key");
                d=heap_getattr(&tuple,g->label_att,desc,&null);
                if(null || DatumGetInt32(d)!=roots[j-1].label)
                    GUARD_ERROR("root points to a different heap key");
                dest->number=(VertexValue){.isnull=true};
                if(p->number){
                    d=heap_getattr(&tuple,p->number,desc,&dest->number.isnull);
                    if(!dest->number.isnull) dest->number.value=DatumGetInt64(d);
                }
                for(a=0;a<2;a++){
                    dest->pair[a]=0;
                    if(!p->col[a]) continue;
                    d=heap_getattr(&tuple,p->col[a],desc,&null);
                    if(!null){
                        const char *raw=DatumGetPointer(d);
                        Size size=VARSIZE_ANY(raw);
                        if(unlikely(!size || size>BLCKSZ || size>space-used))
                            GUARD_ERROR("invalid stored text length");
                        memcpy(arena+used,raw,size);
                        dest->pair[a]=PointerGetDatum(arena+used);
                        used+=MAXALIGN(size);
                    }
                }
                dest->ready=true;
            }
            UnlockReleaseBuffer(buf);
        }
        /* Preserve discovery order even for shuffled heaps. Copy the
         * stored varlena representation, including external TOAST pointers.
         * The snapshot and heap relation lock are still held by the reader. */
        for(i=0;i<len;i++){
            if(!row[i].ready){
                emit_direct(r,rs,roots[i],ids[base+i],depth,p,base+i);
                continue;
            }
            put_projection(r,rs,p,base+i,ids[base+i],depth,&row[i]);
            g->fetches++;
            r->stats.heap_batch_rows++;
        }
    }
    pfree(arena);
    pfree(row);
    pfree(heads);
    return true;
}

/* Only use linear, packed arrays. No Datum[] copy proportional to the
 * number of starting vertices, and no assumption that VIDs are unique. */
static int
array_length_1d(ArrayType *a,Oid type)
{
    if(ARR_ELEMTYPE(a)!=type || ARR_NDIM(a)>1 || ARR_HASNULL(a))
        GUARD_ERROR("expected one-dimensional array without null entries");
    return ArrayGetNItems(ARR_NDIM(a),ARR_DIMS(a));
}

static void
flush_targets(Reader *r,ReturnSetInfo *rs,Projection *p,uint64 *ids,
              unsigned n,Size budget)
{
    unsigned j;
    if(n>=32 && p->mode!=FETCH_DIRECT && emit_heap_layer(r,rs,ids,n,0,p,budget)) return;
    for(j=0;j<n;j++){
        if(!(j%256)) CHECK_FOR_INTERRUPTS();
        emit_direct(r,rs,r->vertices.layer_roots[j],ids[j],0,p,j);
    }
}

/* One statement snapshot and binding for all sources. Walk each type in
 * request order, retaining parallel edges and source multiplicity. Root TIDs
 * are copied out of NODE before any target heap is visited. */
PG_FUNCTION_INFO_V1(pgadj_expand_project);
Datum
pgadj_expand_project(PG_FUNCTION_ARGS)
{
    Reader r={0};
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    Projection p={0};
    ArrayType *sources,*types;
    int64 *src;
    int32 *kinds;
    int ns,nt,dir,i,k;
    bool edges;
    Iter *it;
    Size available=Min((Size)MaxAllocSize,(Size)work_mem*1024);
    Size stride=sizeof(EdgeRef)+sizeof(VertexRoot)+sizeof(uint64);
    unsigned cap=Min((Size)2048,available/3/stride),n=0;
    uint64 *ids;
    if(PG_ARGISNULL(0)||PG_ARGISNULL(1)||PG_ARGISNULL(2)||PG_ARGISNULL(3)||PG_ARGISNULL(4))
        GUARD_ERROR("null expansion argument");
    sources=PG_GETARG_ARRAYTYPE_P(1);
    types=PG_GETARG_ARRAYTYPE_P(3);
    ns=array_length_1d(sources,INT8OID);
    nt=array_length_1d(types,INT4OID);
    src=(int64 *)ARR_DATA_PTR(sources);
    kinds=(int32 *)ARR_DATA_PTR(types);
    dir=direction(PG_GETARG_TEXT_PP(2));
    edges=PG_GETARG_BOOL(4);
    if(!nt || nt>256 || !cap) GUARD_ERROR("expected 1..256 distinct edge types");
    for(i=0;i<nt;i++){
        if(kinds[i]<1 || kinds[i]>32767) GUARD_ERROR("invalid edge type");
        for(k=0;k<i;k++) if(kinds[k]==kinds[i]) GUARD_ERROR("duplicate edge type");
    }
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    plan_projection(&r,fcinfo,5,&p);
    if(edges) require_property(&r);
    r.stats.filter_dir=dir;
    it=palloc0(sizeof(Iter));
    it->reader=&r;
    it->dir=dir;
    if(p.inline_only) cap=1;
    p.edges=palloc(cap*sizeof(EdgeRef));
    ids=palloc(cap*sizeof(uint64));
    r.vertices.layer_roots=palloc(cap*sizeof(VertexRoot));
    available-=cap*stride;
    for(i=0;i<ns;i++){
        Route route;
        CHECK_FOR_INTERRUPTS();
        (void)node_last(r.meta.flags,src[i]);
        if(src[i]<=0) GUARD_ERROR("invalid source vertex");
        it->vid=src[i];
        r.vertices.text_root=NULL;
        r.vertices.project_att=0;
        r.vertices.inline_prop=false;
        /* Decode all requested inline types before any single-type walk. */
        r.stats.filter_type=nt==1 ? kinds[0] : 0;
        r.vertices.projection=edges ? &r.stats : NULL;
        if(!lookup_route(r.node,&r.meta,&r.vertices,it->vid,&route)) continue;
        r.vertices.projection=NULL;
        r.vertices.inline_prop=p.inline_only;
        r.vertices.project_att=p.inline_only ? p.number : 0;
        for(k=0;k<nt;k++){
            r.stats.filter_type=kinds[k];
            stream_init(&it->stream,&r.xd,&r.ds,it->vid,&route,kinds[k],dir,&r.stats);
            while(advance(it)){
                Route ignored;
                uint64 dst=it->item.neighbor;
                p.edges[n]=(EdgeRef){it->vid,it->item.eid,kinds[k],it->value,!edges||it->prop_null};
                if(!p.inline_only) r.vertices.text_root=r.vertices.layer_roots+n;
                if(!lookup_route(r.node,&r.meta,&r.vertices,dst,&ignored))
                    GUARD_ERROR("missing edge endpoint");
                if(p.inline_only){
                    ProjectedRow v={.number=r.vertices.current};
                    put_projection(&r,rs,&p,0,dst,0,&v);
                }else{
                    ids[n++]=dst;
                    if(n==cap){
                        flush_targets(&r,rs,&p,ids,n,available);
                        n=0;
                    }
                }
            }
            stream_free(&it->stream);
        }
    }
    if(n) flush_targets(&r,rs,&p,ids,n,available);
    if(p.inline_only) r.stats.direct_rows=r.stats.rows-r.vertices.inline_hits;
    pfree(it);
    pfree(ids);
    pfree(p.edges);
    pfree(r.vertices.layer_roots);
    close_reader(&r,"expand_project",rs->setResult);
    PG_RETURN_NULL();
}


/* Meet in the last hop. The forward search has already discovered and
 * checked every vertex at distances 0..limit-1. A still-unseen target
 * has distance exactly limit iff its reverse adjacency touches that set.
 * Do not mark a hit in 'seen': a later target cannot use another hit as
 * an extra hop. 'wanted' also de-duplicates the original input array. */
static void
meet_targets(Reader *r,ReturnSetInfo *rs,Iter *it,int type,int dir,int limit,
             ArrayType *set,unsigned char *wanted,const unsigned char *seen)
{
    int count=array_length_1d(set,INT8OID);
    const int64 *ids=(const int64 *)ARR_DATA_PTR(set);
    int j;
    it->dir=dir==2 ? 2 : 1-dir;
    /* advance() consumes fully decoded Adj records, never packed batches. */
    r->stats.key_batches=false;
    it->valid=false;
    r->stats.filter_dir=it->dir;
    for(j=0;j<count;j++){
        uint64 vid=ids[j];
        unsigned char mask=1u<<(vid%8);
        Route route;
        CHECK_FOR_INTERRUPTS();
        if(vid>r->meta.marker || !(wanted[vid/8]&mask) || (seen[vid/8]&mask)) continue;
        wanted[vid/8]&=~mask;
        if(!lookup_route(r->node,&r->meta,&r->vertices,vid,&route)) continue;
        it->vid=vid;
        r->stats.reverse_probes++;
        stream_init(&it->stream,&r->xd,&r->ds,vid,&route,type,it->dir,&r->stats);
        while(advance(it)){
            uint64 id=it->item.neighbor;
            if(!id || id>r->meta.marker) GUARD_ERROR("invalid reverse endpoint");
            r->stats.reverse_edges++;
            if(seen[id/8]&(1u<<(id%8))){
                Datum d[]={Int64GetDatum(vid),Int32GetDatum(limit)};
                bool null[]={false,false};
                tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
                r->stats.rows++;
                r->stats.reverse_hits++;
                break;
            }
        }
        stream_free(&it->stream);
    }
    r->stats.final_depth=limit;
}


/* Unweighted reachability, one row per newly discovered VID. The queue is
 * FIFO by layer. Validate even terminal vertices against the VERTEX heap's
 * own gate, never infer their visibility from the edge's VM bit. */
/* Packed key decoder shared by streaming and materialized traversal.
 * Zero means the duplicate incoming copy of an undirected self-loop. */
static inline uint64
visible_short_key(Iter *it,const uint64 *word,unsigned td,uint64 *prev,LiveMap *map)
{
    Reader *r=it->reader;
    uint64 key=*word,id=key>>48;
    unsigned off=key&511;
    if(unlikely(key<=*prev || id-1>=r->meta.marker || !(key&UINT64CONST(0xffffff000000)) ||
                off-1>=MaxHeapTuplesPerPage))
        GUARD_ERROR("invalid or unordered direct key");
    *prev=key;
    if(it->dir==2 && (td&1) && it->vid==id) return 0;
    if(unlikely(!visible_block(&r->edges,map,(key>>9)&32767))){
        Adj full;
        short_unpack((const char *)word,td,r->meta.marker,&full);
        edge_fetch(it,&full);
    }
    return id;
}


static Datum
run_bfs(FunctionCallInfo fcinfo,bool candidates,bool narrow)
{
    Reader r={0};
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    int depth,limit,dir,type;
    LiveMap map={0};
    bool combined=PG_NARGS()==9;
    bool texts=!candidates && !narrow && PG_NARGS()==8;
    Projection project={0};
    VertexRoot single;
    unsigned char *wanted=NULL;
    uint64 stop_after=0;
    ArrayType *set=NULL;
    CandidateRun *policy=candidates && PG_NARGS()==7 ? fcinfo->flinfo->fn_extra : NULL;
    bool allow_meet=policy!=NULL,force_meet=false;
    bool projected=narrow || (!candidates && PG_NARGS()==7);
    bool filtered=PG_NARGS()==6 || (projected && !PG_ARGISNULL(6));
    AttrNumber output_att=0;
    int64 min_value=0;
    uint64 start,n,limit_bytes,*queue,head=0,tail=0;
    unsigned char *seen;
    Iter *it;
    if(PG_ARGISNULL(0) || PG_ARGISNULL(1) || PG_ARGISNULL(2) || PG_ARGISNULL(3))
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: null BFS key")));
    limit=PG_GETARG_INT32(2);
    if(limit<0 || limit>64)
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: depth must be 0..64")));
    start=PG_GETARG_INT64(1);
    dir=direction(PG_GETARG_TEXT_PP(3));
    type=reltype(fcinfo,4);
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    if(combined){
        plan_projection(&r,fcinfo,5,&project);
        texts=!project.inline_only;
        projected=project.inline_only;
        output_att=project.number;
    }else if(texts){
        if(PG_ARGISNULL(5) || PG_ARGISNULL(6) || PG_ARGISNULL(7))
            GUARD_ERROR("null text projection or mode");
        project.col[0]=text_column(&r,PG_GETARG_TEXT_PP(5));
        project.col[1]=text_column(&r,PG_GETARG_TEXT_PP(6));
        project.mode=fetch_mode(PG_GETARG_TEXT_PP(7));
    }else if(projected){
        output_att=vertex_column(&r,PG_ARGISNULL(5) ? NULL : PG_GETARG_TEXT_PP(5));
        if(narrow){
            if(PG_ARGISNULL(7)) GUARD_ERROR("null property fetch mode");
            project.narrow=true;
            project.number=output_att;
            project.mode=fetch_mode(PG_GETARG_TEXT_PP(7));
            project.inline_only=project.mode==FETCH_AUTO && r.vertices.enabled &&
                                output_att==r.meta.vertex_attr;
            texts=!project.inline_only;
        }
    }
    if(filtered){
        if(PG_ARGISNULL(projected ? 6 : 5)) ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
                                        errmsg("pgadj: null property lower bound")));
        require_property(&r);
        min_value=PG_GETARG_INT64(projected ? 6 : 5);
    }
    if(candidates && (PG_ARGISNULL(5) || PG_ARGISNULL(6) || PG_GETARG_INT32(6)<=0))
        GUARD_ERROR("expected candidate VIDs and positive distance cutoff count");
    if(candidates && PG_NARGS()==8){
        char *strategy;
        if(PG_ARGISNULL(7)) GUARD_ERROR("null candidate strategy");
        strategy=text_to_cstring(PG_GETARG_TEXT_PP(7));
        force_meet=!strcmp(strategy,"meet");
        allow_meet=force_meet || !strcmp(strategy,"auto");
        if(!allow_meet && strcmp(strategy,"forward"))
            GUARD_ERROR("unknown candidate strategy");
    }
    /* Edge predicate positions refer to the original signature. */
    if(narrow) projected=project.inline_only;
    (void)node_last(r.meta.flags,PG_GETARG_INT64(1));
    if(!start) GUARD_ERROR("zero start vertex");
    n=r.meta.marker;
    if(start>n || !limit){
        close_reader(&r,candidates ? "bfs_candidates" : combined ? "bfs_project" : narrow ? "bfs_vertex" : texts ? "bfs_text" : projected ? "bfs_vertex" : "bfs",rs->setResult);
        PG_RETURN_NULL();
    }
    limit_bytes=Min((uint64)MaxAllocSize,(uint64)work_mem*1024);
    if(n>limit_bytes/sizeof(uint64) || n*sizeof(uint64)+n/8+1>limit_bytes)
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
                  errmsg("pgadj: BFS queue and visited set exceed work_mem or memory allocation limit")));
    if(candidates){
        int count;
        const int64 *ids;
        int j;
        set=PG_GETARG_ARRAYTYPE_P(5);
        count=array_length_1d(set,INT8OID);
        ids=(const int64 *)ARR_DATA_PTR(set);
        if(n*sizeof(uint64)+2*(n/8+1)>limit_bytes)
            ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
                           errmsg("pgadj: candidate bitmap exceeds BFS work_mem")));
        wanted=palloc0(n/8+1);
        limit_bytes-=n/8+1;
        for(j=0;j<count;j++){
            uint64 id=ids[j];
            unsigned char mask=1u<<(id%8);
            if(!(j%1024)) CHECK_FOR_INTERRUPTS();
            if(ids[j]<=0) GUARD_ERROR("invalid candidate VID");
            if(id>n || id==start || (wanted[id/8]&mask)) continue;
            wanted[id/8]|=mask;
            r.stats.candidate_count++;
        }
        stop_after=Min((uint64)PG_GETARG_INT32(6),r.stats.candidate_count);
        if(!stop_after) limit=0;
    }
    queue=palloc(n*sizeof(uint64));
    seen=palloc0(n/8+1);
    queue[tail++]=start;
    seen[start/8]|=1u<<(start%8);
    it=palloc(sizeof(Iter));
#ifdef PGADJ_TEST
    /* Exercise first use with dirty scratch space in the lab build. */
    memset(it,0xa5,sizeof(*it));
#endif
    it->reader=&r;
    it->dir=dir;
    r.stats.filter_type=type;
    r.stats.filter_dir=dir;
    for(depth=0;depth<=limit && head<tail;depth++){
        uint64 start_of_layer=head,end=tail;
        bool batched,emitted=false,meet=false;
        Size budget=limit_bytes-(n*sizeof(uint64)+n/8+1);
        /* Filter output only, never transit vertices. Stop before expanding
         * the first sufficient layer, retaining every tie for SQL ORDER BY. */
        if(depth && wanted && depth<limit){
            uint64 hits=r.stats.rows,j;
            for(j=head;j<end;j++){
                uint64 id=queue[j];
                if(!(j%4096)) CHECK_FOR_INTERRUPTS();
                if(wanted[id/8]&(1u<<(id%8))) hits++;
                if(hits>=stop_after){limit=depth;break;}
            }
            if(allow_meet && depth+1==limit){
                uint64 left=r.stats.candidate_count-hits;
                /* Conservative margin for random target reads. Duplicate-heavy
                 * inputs can make a second pass over the array expensive. */
                uint64 items=ArrayGetNItems(ARR_NDIM(set),ARR_DIMS(set));
                r.stats.meet_frontier=end-head;
                r.stats.meet_remaining=left;
                meet=force_meet || (left*4+8<end-head && items<=64*(end-head));
                if(meet){
                    limit=depth;
                    r.stats.meet_used=true;
                }
            }
        }
        r.stats.final_depth=depth;
        if(depth && texts) r.vertices.text_root=&single;
        if(depth && projected){
            r.vertices.project_att=output_att;
            r.vertices.inline_prop=r.vertices.enabled && output_att==r.meta.vertex_attr;
        }
        batched=read_frontier(r.node,&r.meta,&r.vertices,
                           queue+head,end-head,budget,&r.stats,depth<limit);
        if(depth && texts && project.mode!=FETCH_DIRECT && batched){
            /* read_frontier has freed its bucket array by now. */
            Size kept=(end-head)*(sizeof(VertexRoot)+(depth<limit ? sizeof(Route) : 0));
            if(kept<=budget)
                emitted=emit_heap_layer(&r,rs,queue+head,end-head,depth,&project,budget-kept);
        }
        if(!depth) r.stats.key_batches=!r.stats.project && type && type==(coverage(&r.meta)&65535);
        if(depth==limit) r.vertices.projection=NULL;
        while(head<end){
            uint64 vid=queue[head++];
            Route route;
            const Adj *batch;
            unsigned len;
            CHECK_FOR_INTERRUPTS();
            if(!batched && !lookup_route(r.node,&r.meta,&r.vertices,vid,&route)){
                if(!depth) break;
                GUARD_ERROR("missing BFS endpoint");
            }
            if(depth && !emitted && texts){
                emit_direct(&r,rs,batched ? r.vertices.layer_roots[head-1-start_of_layer] : single,
                            vid,depth,&project,head-1-start_of_layer);
            }else if(depth && combined && !emitted){
                ProjectedRow v={0};
                v.number=batched ? r.vertices.layer_values[head-1-start_of_layer] : r.vertices.current;
                put_projection(&r,rs,&project,0,vid,depth,&v);
            }else if(depth && !emitted && (!wanted || (wanted[vid/8]&(1u<<(vid%8))))){
                Datum d[]={Int64GetDatum(vid),Int32GetDatum(depth),0};
                bool null[]={false,false,false};
                if(projected){
                    VertexValue *v=batched ? &r.vertices.layer_values[head-1-start_of_layer] : &r.vertices.current;
                    null[2]=v->isnull;
                    if(!null[2]) d[2]=Int64GetDatum(v->value);
                }
                tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
                r.stats.rows++;
            }
            if(depth==limit) continue;
            it->vid=vid;
            stream_init(&it->stream,&r.xd,&r.ds,vid,
                        batched ? &r.vertices.layer_routes[head-1-start_of_layer] : &route,
                        type,dir,&r.stats);
            while((len=stream_batch(&it->stream,&batch))!=0){
                unsigned j;
                if(!batch){
                    /* The VM is still consulted for every examined edge.
                     * Decode a complete Adj only on the heap path. */
                    const uint64 *words=it->stream.cursor.words+it->stream.raw_start;
                    unsigned td=it->stream.raw_td;
                    uint64 prev=0;
                    r.stats.direct_keys+=len;
                    for(j=0;j<len;j++){
                        uint64 id=visible_short_key(it,words+j,td,&prev,&map);
                        unsigned char mask=1u<<(id%8);
                        if(!id) continue;
                        if(seen[id/8]&mask) continue;
                        if(tail>=n) GUARD_ERROR("BFS queue overflow");
                        seen[id/8]|=mask;
                        queue[tail++]=id;
                    }
                    continue;
                }
                for(j=0;j<len;j++){
                    const Adj *a=batch+j;
                    uint64 id=a->neighbor;
                    unsigned char mask=1u<<(id%8);
                    if(dir==2 && (a->td&1) && vid==id) continue;
                    if(filtered){
                        edge_value(it,a,&map);
                        if(it->prop_null || it->value<min_value) continue;
                    }else if(!edge_visible(&r.edges,&map,&a->root)) edge_fetch(it,a);
                    if(!id || id>n) GUARD_ERROR("BFS endpoint outside graph");
                    if(seen[id/8]&mask) continue;
                    if(tail>=n) GUARD_ERROR("BFS queue overflow");
                    seen[id/8]|=mask;
                    queue[tail++]=id;
                }
            }
            stream_free(&it->stream);
        }
        if(meet)
            meet_targets(&r,rs,it,type,dir,depth+1,set,wanted,seen);
        if(r.vertices.layer_roots){
            pfree(r.vertices.layer_roots);
            r.vertices.layer_roots=NULL;
        }
        if(r.vertices.layer_routes){
            pfree(r.vertices.layer_routes);
            r.vertices.layer_routes=NULL;
        }
        if(r.vertices.layer_values){
            pfree(r.vertices.layer_values);
            r.vertices.layer_values=NULL;
        }
    }
    if(policy)
        *policy=(CandidateRun){r.stats.meet_used,r.stats.reverse_probes,r.stats.reverse_edges,
                               r.stats.reverse_hits,r.stats.meet_frontier,r.stats.meet_remaining,
                               r.stats.final_depth};
    pfree(it);
    if(wanted) pfree(wanted);
    pfree(seen);
    pfree(queue);
    close_reader(&r,candidates ? "bfs_candidates" : combined ? "bfs_project" : narrow ? "bfs_vertex" : texts ? "bfs_text" : projected ? "bfs_vertex" : "bfs",rs->setResult);
    PG_RETURN_NULL();
}


PG_FUNCTION_INFO_V1(pgadj_bfs);
Datum pgadj_bfs(PG_FUNCTION_ARGS){ return run_bfs(fcinfo,false,false); }

PG_FUNCTION_INFO_V1(pgadj_bfs_value);
Datum pgadj_bfs_value(PG_FUNCTION_ARGS){ return run_bfs(fcinfo,false,true); }

PG_FUNCTION_INFO_V1(pgadj_bfs_candidates);
Datum pgadj_bfs_candidates(PG_FUNCTION_ARGS){ return run_bfs(fcinfo,true,false); }

PG_FUNCTION_INFO_V1(pgadj_last_scan);
Datum pgadj_last_scan(PG_FUNCTION_ARGS)
{
    char *out;
    admin_only();
    if(!method) PG_RETURN_NULL();
    out=psprintf("{\"method\":\"%s\",\"directories\":" UINT64_FORMAT
           ",\"branches\":" UINT64_FORMAT ",\"leaves\":" UINT64_FORMAT
           ",\"checks\":" UINT64_FORMAT ",\"probes\":" UINT64_FORMAT
           ",\"rows\":" UINT64_FORMAT ",\"result_spilled\":%s,\"result_bytes\":" INT64_FORMAT
           ",\"cursor_bytes\":%zu,\"visibility\":\"%s\",\"vertex_heap\":" UINT64_FORMAT
           ",\"vertex_vm\":" UINT64_FORMAT ",\"edge_heap\":" UINT64_FORMAT
           ",\"edge_vm\":" UINT64_FORMAT ",\"property_decodes\":" UINT64_FORMAT
           ",\"packed_keys\":" UINT64_FORMAT ",\"direct_keys\":" UINT64_FORMAT
           ",\"vertex_fetch_inits\":" UINT64_FORMAT ",\"vertex_inline\":" UINT64_FORMAT
           ",\"vertex_text_rows\":" UINT64_FORMAT
           ",\"heap_batches\":" UINT64_FORMAT ",\"heap_groups\":" UINT64_FORMAT
           ",\"heap_batch_rows\":" UINT64_FORMAT
           ",\"meet_used\":%s,\"reverse_probes\":" UINT64_FORMAT
           ",\"reverse_edges\":" UINT64_FORMAT ",\"reverse_hits\":" UINT64_FORMAT
           ",\"meet_frontier\":" UINT64_FORMAT ",\"meet_remaining\":" UINT64_FORMAT
           ",\"candidate_count\":" UINT64_FORMAT ",\"final_depth\":" UINT64_FORMAT
           ",\"direct_rows\":" UINT64_FORMAT ",\"decision_rows\":" UINT64_FORMAT
           ",\"decision_pages\":" UINT64_FORMAT ",\"sparse_chunks\":" UINT64_FORMAT
           ",\"terminal_pages\":" UINT64_FORMAT ",\"terminal_rows\":" UINT64_FORMAT
           ",\"route_pages\":" UINT64_FORMAT ",\"route_rows\":" UINT64_FORMAT "}",method,last.directories,last.branches,last.leaves,last.checks,
           last.probes,last.rows,spilled ? "true":"false",space_used,sizeof(Iter),
           visibility,vertex_fetches,vertex_hits,last.checks,edge_hits,last.property_decodes,last.packed_keys,last.direct_keys,vertex_fetch_inits,vertex_inline,
           last.text_rows,last.heap_batches,last.heap_groups,last.heap_batch_rows,
           last.meet_used ? "true":"false",last.reverse_probes,last.reverse_edges,
           last.reverse_hits,last.meet_frontier,last.meet_remaining,
           last.candidate_count,last.final_depth,
           last.direct_rows,last.decision_rows,last.decision_pages,last.sparse_chunks,
           last.terminal_pages,last.terminal_rows,last.route_pages,last.route_rows);
    PG_RETURN_DATUM(DirectFunctionCall1(jsonb_in,CStringGetDatum(out)));
}

/* Explicit integrity walk. Does not claim to count snapshot-visible rows. */
PG_FUNCTION_INFO_V1(pgadj_dense_info);
Datum pgadj_dense_info(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Iter *it;
    StringInfoData s;
    unsigned i;
    if(PG_ARGISNULL(0) || PG_ARGISNULL(1)) GUARD_ERROR("null diagnostic argument");
    open_reader(&r,PG_GETARG_DATUM(0),false);
    it=iterator(&r,PG_GETARG_INT64(1),reltype(fcinfo,2),2);
    initStringInfo(&s);
    appendStringInfo(&s,"{\"directories\":%u,\"groups\":[",(unsigned)r.stats.directories);
    for(i=0;i<it->stream.ng;i++){
        DenseGroup *g=&it->stream.groups[i];
        unsigned height=it->stream.preloaded ? 1 : dense_verify(&r.ds,it->vid,g);
        appendStringInfo(&s,"%s{\"type\":%u,\"dir\":\"%s\",\"root\":%u,\"first\":%u,"
                         "\"last\":%u,\"height\":%u,\"physical\":" UINT64_FORMAT "}",
                         i ? "," : "",g->td>>1,g->td&1 ? "IN":"OUT",g->root,g->first,g->last,height,g->count);
    }
    appendStringInfoString(&s,"]}");
    stream_free(&it->stream);
    close_reader(&r,"verify",NULL);
    method=NULL;
    PG_RETURN_DATUM(DirectFunctionCall1(jsonb_in,CStringGetDatum(s.data)));
}

#ifdef PGADJ_TEST
/* Compare the live-byte path with an independent PostgreSQL pin, including
 * both directions across the 32672-block boundary. No graph DML required. */
PG_FUNCTION_INFO_V1(pgadj_test_vm_probe);
Datum
pgadj_test_vm_probe(PG_FUNCTION_ARGS)
{
    HeapGate g={0};
    LiveMap map={0};
    Buffer other=InvalidBuffer;
    uint64 i;
    admin_only();
    g.heap=table_open(PG_GETARG_OID(0),AccessShareLock);
    if(g.heap->rd_rel->relam!=HEAP_TABLE_AM_OID || IsolationIsSerializable())
        GUARD_ERROR("probe requires ordinary heap and MVCC");
    g.blocks=RelationGetNumberOfBlocks(g.heap);
    g.enabled=true;
    for(i=0;i<2*(uint64)g.blocks;i++){
        BlockNumber blk=i<g.blocks ? i : 2*(uint64)g.blocks-i-1;
        ItemPointerData tid;
        if(!(i&1023)) CHECK_FOR_INTERRUPTS();
        ItemPointerSet(&tid,blk,1);
        if(edge_visible(&g,&map,&tid)!=VM_ALL_VISIBLE(g.heap,blk,&other))
            GUARD_ERROR("VM probe disagrees with PostgreSQL");
    }
    if(BufferIsValid(g.vm)) ReleaseBuffer(g.vm);
    if(BufferIsValid(other)) ReleaseBuffer(other);
    table_close(g.heap,AccessShareLock);
    PG_RETURN_INT64(g.hits);
}
#endif

/* Level-synchronous, unweighted shortest distance. The two discovered balls
 * are disjoint at each layer boundary. A crossing edge therefore realizes
 * the lower bound depth_left + depth_right + 1 even with unequal depths. */
PG_FUNCTION_INFO_V1(pgadj_shortest_distance);
Datum
pgadj_shortest_distance(PG_FUNCTION_ARGS)
{
    Reader r={0};
    uint64 seeds[2]={PG_GETARG_INT64(1),PG_GETARG_INT64(2)};
    int dir=direction(PG_GETARG_TEXT_PP(3)), type=reltype(fcinfo,4);
    int limit=PG_GETARG_INT32(5), depth=0;
    uint32 *q[2];
    uint64 head[2]={0,0}, tail[2]={1,1}, n;
    uint8 *side;
    Iter *it;
    Route route;
    int i;
    bool met=false;

    if(limit < -1 || !seeds[0] || !seeds[1])
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
                       errmsg("pgadj: invalid endpoints or distance bound")));
    open_reader(&r,PG_GETARG_DATUM(0),true);
    n=r.meta.marker;
    for(i=0;i<2;i++){
        (void)node_last(r.meta.flags,seeds[i]);
        if(seeds[i]>n || !lookup_route(r.node,&r.meta,&r.vertices,seeds[i],&route)){
            close_reader(&r,"shortest_distance",NULL);
            PG_RETURN_NULL();
        }
    }
    if(seeds[0]==seeds[1]){
        r.stats.rows=1;
        close_reader(&r,"shortest_distance",NULL);
        PG_RETURN_INT32(0);
    }
    /* The existing work_mem/MaxAllocSize bound proves that every
     * queued VID fits in uint32, even for a sparsely populated W64 layout. */
    if(n>PG_UINT32_MAX || n>(Min((uint64)MaxAllocSize,(uint64)work_mem*1024)-1)/(2*sizeof(uint32)+1))
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
                       errmsg("pgadj: shortest path frontiers exceed work_mem")));
    side=palloc0(n+1);
    for(i=0;i<2;i++){
        q[i]=palloc(n*sizeof(uint32));
        q[i][0]=seeds[i];
        side[seeds[i]]=i+1;
    }
    it=palloc0(sizeof(Iter));
    it->reader=&r;
    r.stats.filter_type=type;
    r.stats.filter_dir=dir;
    while(head[0]<tail[0] && head[1]<tail[1] && (limit<0 || depth<limit) && !met){
        int s=(tail[1]-head[1] < tail[0]-head[0]);
        uint64 end=tail[s];
        depth++;
        it->dir=dir==2 ? 2 : (dir^s);
        while(head[s]<end && !met){
            uint64 v=q[s][head[s]++];
            CHECK_FOR_INTERRUPTS();
            if(!lookup_route(r.node,&r.meta,&r.vertices,v,&route))
                GUARD_ERROR("missing shortest path vertex");
            it->vid=v;
            stream_init(&it->stream,&r.xd,&r.ds,v,&route,type,it->dir,&r.stats);
            while(advance(it)){
                uint64 w=it->item.neighbor;
                if(!w || w>n) GUARD_ERROR("shortest path endpoint outside NODE");
                if(side[w]){
                    if(side[w]!=s+1){met=true;break;}
                    continue;
                }
                if(tail[s]>=n) GUARD_ERROR("shortest path queue overflow");
                side[w]=s+1;
                q[s][tail[s]++]=w;
            }
            stream_free(&it->stream);
        }
    }
    pfree(it);
    pfree(side);
    pfree(q[0]);
    pfree(q[1]);
    r.stats.final_depth=depth;
    r.stats.rows=met;
    close_reader(&r,"shortest_distance",NULL);
    if(!met) PG_RETURN_NULL();
    PG_RETURN_INT32(depth);
}
#include "reach.inc"
#include "multi.inc"
#include "reduce.inc"

#include "expand.inc"
#include "program.inc"
