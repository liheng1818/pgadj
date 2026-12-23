/* Typed SQL path. No per-edge JSON or full adjacency array. The SRF's
 * result tuplestore is managed by PostgreSQL and may spill at work_mem. */
#include "rxd.h"
#include "access/table.h"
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
    AttrNumber keys[4];
    BlockNumber edgeblocks;
} Reader;

typedef struct Iter {
    Stream stream;
    Reader *reader;
    uint64 vid;
    int dir;
    Adj item;
    ItemPointerData visible;
    bool valid;
} Iter;

static Stats last;
static const char *method;
static bool spilled;
static int64 space_used;

static void
open_reader(Reader *r,Datum name)
{
    Oid arg=TEXTOID;
    Datum cols[9];
    const char *keys[]={"src","dst","eid","type_id"};
    int i;
    admin_only();
    method=NULL;
    if(SPI_connect()!=SPI_OK_CONNECT) elog(ERROR,"cannot enter SPI");
    if(SPI_execute_with_args("SELECT node,graph_id,generation,v,e,layout,maxvid,rxd,dense "
                             "FROM pgadj._bound($1)",1,&arg,&name,NULL,false,1)!=SPI_OK_SELECT ||
       SPI_processed!=1) GUARD_ERROR("graph not found");
    for(i=0;i<9;i++){
        bool null;
        cols[i]=SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,i+1,&null);
        if(null) GUARD_ERROR("incomplete graph binding");
    }
    SPI_finish();
    r->node=open_part(DatumGetObjectId(cols[0]),NODE,AccessShareLock);
    r->meta=check_page(r->node,0,DatumGetInt64(cols[1]),DatumGetInt64(cols[2]),NODE,InvalidOid);
    if(!r->meta.flags || r->meta.flags!=DatumGetInt32(cols[5]) ||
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
    r->edgeblocks=RelationGetNumberOfBlocks(r->edge);
    r->scan=table_index_fetch_begin(r->edge);
    r->slot=table_slot_create(r->edge,NULL);
}

static void
close_reader(Reader *r,const char *mode,Tuplestorestate *store)
{
    char *kind;
    ExecDropSingleTupleTableSlot(r->slot);
    table_index_fetch_end(r->scan);
    table_close(r->edge,NoLock);
    table_close(r->vertex,NoLock);
    relation_close(r->ds.r,NoLock);
    relation_close(r->xd.r,NoLock);
    relation_close(r->node,NoLock);
    last=r->stats;
    method=mode;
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
    (void)lookup_route(r->node,&r->meta,r->vertex,vid,&route);
    stream_init(&it->stream,&r->xd,&r->ds,vid,&route,type,dir,&r->stats);
    return it;
}

static bool
advance(Iter *it)
{
    Reader *r=it->reader;
    Adj *a=&it->item;
    while(stream_next(&it->stream,a)){
        bool again=false,dead=false;
        ItemPointerData tid=a->root;
        uint64 expect[4]={it->vid,a->neighbor,a->eid,a->td>>1};
        int i;
        if((r->stats.checks&1023)==0) CHECK_FOR_INTERRUPTS();
        if(a->td&1){
            if(it->dir==2 && it->vid==a->neighbor) continue;
            expect[0]=a->neighbor;
            expect[1]=it->vid;
        }
        if(ItemPointerGetBlockNumber(&tid)>=r->edgeblocks) GUARD_ERROR("edge root outside heap");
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
        ExecClearTuple(r->slot);
        r->stats.checks++;
        it->valid=true;
        return true;
    }
    it->valid=false;
    return false;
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
expand(FunctionCallInfo fcinfo,bool into,bool exists)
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
    if(!exists) InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0));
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
        tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
    }
    stream_free(&it->stream);
    close_reader(&r,exists ? "exists" : into ? "into" : "all",exists ? NULL : rs->setResult);
    if(exists) PG_RETURN_BOOL(r.stats.rows>0);
    PG_RETURN_NULL();
}

PG_FUNCTION_INFO_V1(pgadj_expand);
Datum pgadj_expand(PG_FUNCTION_ARGS){return expand(fcinfo,false,false);}
PG_FUNCTION_INFO_V1(pgadj_expand_into);
Datum pgadj_expand_into(PG_FUNCTION_ARGS){return expand(fcinfo,true,false);}
PG_FUNCTION_INFO_V1(pgadj_has_edge);
Datum pgadj_has_edge(PG_FUNCTION_ARGS){return expand(fcinfo,true,true);}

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
    open_reader(&r,PG_GETARG_DATUM(0));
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
           ",\"cursor_bytes\":%zu}",method,last.directories,last.branches,last.leaves,last.checks,
           last.probes,last.rows,spilled ? "true":"false",space_used,sizeof(Iter));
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
    open_reader(&r,PG_GETARG_DATUM(0));
    it=iterator(&r,PG_GETARG_INT64(1),reltype(fcinfo,2),2);
    initStringInfo(&s);
    appendStringInfo(&s,"{\"directories\":%u,\"groups\":[",(unsigned)r.stats.directories);
    for(i=0;i<it->stream.ng;i++){
        DenseGroup *g=&it->stream.groups[i];
        unsigned height=dense_verify(&r.ds,it->vid,g);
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
