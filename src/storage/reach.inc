/* V7 reachability semantics on V8 frozen readers. A pull cursor is owned
 * by the executor, never by the per-tuple expression context. */
#include "reach.h"
typedef struct Reach {
    Reader r;
    Reader *borrowed;  /* Optional pipeline reader, owned by GDatabase. */
    Iter it;
    int kind,dir,limit,depth,path;
    uint64 head,end,tail,capacity,maxq;
    uint64 *queue;
    unsigned char *seen;
    bool active;
    ReachMetrics *metrics;
} Reach;

static inline Reader *reach_reader(Reach *s)
{
    return s->borrowed ? s->borrowed : &s->r;
}

static void
reset_iter(Reader *r,Iter *it,uint64 id,int kind,int dir)
{
    Route route={0};
    stream_free(&it->stream);
    it->reader=r;
    it->vid=id;
    it->dir=dir;
    r->stats.filter_type=kind;
    r->stats.filter_dir=dir;
    lookup_route(r->node,&r->meta,&r->vertices,id,&route);
    stream_init(&it->stream,&r->xd,&r->ds,id,&route,kind,dir,&r->stats);
}

static bool
enqueue(Reach *s,uint64 v)
{
    unsigned char m=1u<<(v%8);
    if(!v || v>reach_reader(s)->meta.marker) GUARD_ERROR("invalid traversal endpoint");
    if(s->seen[v/8]&m) return false;
    s->seen[v/8]|=m;
    if(s->tail==s->capacity){
        uint64 n=Min(s->maxq,2*s->capacity);
        if(n<=s->capacity)
            ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("pgadj: frontier exceeds work_mem")));
        s->queue=repalloc(s->queue,n*sizeof(uint64));
        s->capacity=n;
    }
    s->queue[s->tail++]=v;
    return true;
}

static int
vid_order(const void *a,const void *b)
{
    uint64 x=*(const uint64*)a,y=*(const uint64*)b;
    return (x>y)-(x<y);
}

static void
start_queue(Reach *s,const int64 *ids,int n)
{
    Size avail=Min((Size)MaxAllocSize,(Size)work_mem*1024);
    Size bytes;
    bytes=reach_reader(s)->meta.marker/8+1;
    if(bytes+sizeof(uint64)>avail)
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("pgadj: visited set exceeds work_mem")));
    s->maxq=(avail-bytes)/sizeof(uint64);
    s->seen=palloc0(bytes);
    s->capacity=Min(s->maxq,128);
    s->queue=palloc(s->capacity*sizeof(uint64));
    for(int j=0;j<n;j++){
        if(ids[j]<=0) GUARD_ERROR("expected positive VID");
        if(ids[j]<=reach_reader(s)->meta.marker) enqueue(s,ids[j]);
    }
    s->end=s->tail;
    s->metrics->opens++;
    s->metrics->effective=s->path;
}

Reach *
pgadj_reach_open(Datum *args,int mode,ReachMetrics *metrics)
{
    Reach *s=palloc0(sizeof(Reach));
    ArrayType *arr=DatumGetArrayTypeP(args[1]);
    int n=array_length_1d(arr,INT8OID);
    const int64 *ids=(const int64*)ARR_DATA_PTR(arr);
    s->kind=DatumGetInt32(args[2]);
    s->dir=DatumGetInt32(args[3]);
    s->limit=DatumGetInt32(args[4]);
    s->path=mode;
    s->metrics=metrics;
    if(s->limit<1 || s->limit>64 || s->kind<=0 || s->kind>32767 || s->dir<0 || s->dir>2)
        ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("pgadj: invalid reach type, direction or depth")));
    open_reader(&s->r,args[0],true);
    start_queue(s,ids,n);
    return s;
}

static bool
next_source(Reach *s)
{
    if(s->head==s->end){
        uint64 width=s->tail-s->end;
        if(++s->depth>=s->limit || !width) return false;
        /* Re-price with the observed frontier at a layer barrier. Sorting
         * never changes the set of visited vertices or the current depth. */
        if(s->path && !pgadj_reach_force && pgadj_reach_adaptive)
            s->path=width<16 ? 1 : width>=256 ? 3 : 2;
        s->metrics->effective=s->path;
        if(s->path==3){
            qsort(s->queue+s->head,width,sizeof(uint64),vid_order);
            s->metrics->ordered++;
        }
        s->end=s->tail;
    }
    CHECK_FOR_INTERRUPTS();
    reset_iter(reach_reader(s),&s->it,s->queue[s->head++],s->kind,s->dir);
    s->active=true;
    return true;
}

bool
pgadj_reach_next(Reach *s,uint64 *out)
{
    for(;;){
        if(s->active){
            while(advance(&s->it)){
                uint64 id=s->it.item.neighbor;
                s->metrics->edges++;
                if(!enqueue(s,id)) continue;
                if(!s->depth) s->metrics->degree++;
                *out=id;
                s->metrics->rows++;
                reach_reader(s)->stats.rows++;
                return true;
            }
            s->active=false;
        }
        if(!next_source(s)) return false;
    }
}
void
pgadj_reach_close(Reach *s)
{
    stream_free(&s->it.stream);
    if(!s->borrowed) close_reader(&s->r,"reach",NULL);
}

PG_FUNCTION_INFO_V1(pgadj_reach8);
Datum
pgadj_reach8(PG_FUNCTION_ARGS)
{
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    Datum args[5];
    Reach *s;
    ReachMetrics metrics={0};
    uint64 id;
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    for(int j=0;j<5;j++) args[j]=PG_GETARG_DATUM(j);
    s=pgadj_reach_open(args,0,&metrics);
    while(pgadj_reach_next(s,&id)){
        bool null=false;
        Datum v=Int64GetDatum(id);
        tuplestore_putvalues(rs->setResult,rs->setDesc,&v,&null);
    }
    pgadj_reach_close(s);
    PG_RETURN_NULL();
}
