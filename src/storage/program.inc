/* Storage adapter for a whole Cypher statement. All branches share a single
 * frozen generation, snapshot, heap fetch handle and GraphExpand iterator. */
#include "program.h"
#include "access/genam.h"
#include "catalog/pg_am_d.h"
#include "catalog/pg_opfamily_d.h"
#include "utils/fmgroids.h"
#include "utils/rel.h"

typedef struct GRoot {
    int64 vid;
    VertexRoot root;
    VertexValue hot;
    bool visible;
} GRoot;

struct GDatabase {
    GDml binding;
    MemoryContext owner;
    Reader r;
    Iter it;
    GArcCursor *idle;
    GInfo *info;
    int64 last;
    BlockNumber prev_block;
    int vatt,latt;
    /* Cache the relation only. Scan state and slots remain short lived,
     * since the executor resets its per-row arena between index probes. */
    int seed_att;
    Relation seed_index;
    /* Allocate cache lines in small chunks. Short traversals usually
     * inspect very few vertex properties, often just the seed. */
    GRoot *roots[64];
};

/* Return the unique, non-seed endpoint count. For a projection, pass the
 * new FIFO suffix before the next append or layer sort can invalidate it.
 * The consumer cannot suspend this stream or take another graph snapshot.
 * A negative result declines the plan before publishing any endpoints. */
int
gx_endpoints(GDatabase *db,int64 vid,int kind,int dir,int limit,
             GEndpointSink emit,void *arg)
{
    Reader *r=&db->r;
    ExpandStats *stats=&db->info->storage;
    uint64 marker=r->meta.marker,id,before=r->edges.hits+r->stats.checks;
    Size budget=Min((Size)MaxAllocSize,(Size)work_mem*1024);
    Reach *s;
    ReachMetrics metrics={0};
    LiveMap map={0};
    bool saved_keys=r->stats.key_batches,saved_project=r->stats.project;
    int saved_prop=r->prop,n;
    if(marker/8+1>=budget || marker>(budget-marker/8-1)/sizeof(uint64))
        return -1;
    s=palloc0(sizeof(*s));
    s->borrowed=r;
    if(pgadj_sorted_routes && pgadj_endpoint_batches)
        s->route_budget=budget-(marker/8+1)-marker*sizeof(uint64);
    s->kind=kind;s->dir=dir;s->limit=limit;s->path=1;
    s->metrics=&metrics;
    db->last=0;
    r->stats.project=false;
    r->prop=0;
    r->stats.key_batches=pgadj_endpoint_batches && kind==(coverage(&r->meta)&65535);
    start_queue(s,&vid,1);
    if(pgadj_endpoint_batches){
        uint64 pos=s->tail;
        while(reach_fragment(s,&map,stats)){
            if(emit && emit(arg,s->queue+pos,(int)(s->tail-pos),s->depth+1))
                s->limit=s->depth+1;
            pos=s->tail;
        }
        metrics.edges=r->edges.hits+r->stats.checks-before;
    }else{
        while(pgadj_reach_next(s,&id))
            if(emit && emit(arg,&id,1,s->depth+1)) s->limit=s->depth+1;
    }
    n=(int)s->tail-1;
    stats->arcs+=metrics.edges;
    stats->ordered+=metrics.ordered;
    db->info->route_keys+=s->route_keys;
    db->info->route_blocks+=s->route_blocks;
    db->info->bitmap_sorts+=s->bitmap_sorts;
    db->info->reach_visits+=s->head;
    db->info->reach_reuse+=metrics.edges-n;
    pgadj_reach_close(s);
    pfree(s->queue);
    db->info->visited_bytes=Max(db->info->visited_bytes,s->seen_bytes);
    if(s->seen) pfree(s->seen);
    if(s->small) pfree(s->small);
    pfree(s);
    r->stats.key_batches=saved_keys;
    r->stats.project=saved_project;
    r->prop=saved_prop;
    return n;
}

GDml
gx_validated_binding(GDatabase *db)
{
    return db->binding;
}

GDatabase *
gx_open(ExpandSpec *spec,GInfo *info)
{
    GDatabase *db=palloc0(sizeof(*db));
    db->info=info;
    db->owner=CurrentMemoryContext;
    native_reader(&db->r,spec,&db->binding);
    db->vatt=get_attnum(spec->heap,"vid");
    db->latt=get_attnum(spec->heap,"label_id");
    if(db->vatt<=0 || db->latt<=0) GUARD_ERROR("bad vertex keys");
    return db;
}

static TupleTableSlot *
gx_slot(GDatabase *db,GRoot *v)
{
    HeapGate *g=&db->r.vertices;
    if(v->vid!=db->last || TupIsNull(g->vslot)){
        MemoryContext old=MemoryContextSwitchTo(db->owner);
        fetch_vertex_slot(g,v->root.tid,v->vid,v->root.label);
        MemoryContextSwitchTo(old);
        db->last=v->vid;
        {
            BlockNumber blk=ItemPointerGetBlockNumber(&v->root.tid);
            if(!db->info->storage.vertex_heap || blk!=db->prev_block)
                db->info->heap_runs++;
            db->prev_block=blk;
        }
        db->info->storage.vertex_heap++;
    }
    return g->vslot;
}

static GRoot *
gx_root(GDatabase *db,int64 vid)
{
    Reader *r=&db->r;
    HeapGate *g=&r->vertices;
    Route route={0};
    GRoot *v,**chunk;
    if(vid<1) GUARD_ERROR("invalid vertex");
    chunk=&db->roots[(vid/64)%lengthof(db->roots)];
    if(!*chunk) *chunk=MemoryContextAllocZero(db->owner,64*sizeof(GRoot));
    v=*chunk+(vid%64);
    if(v->vid==vid) return v;
    g->text_root=&v->root;
    g->inline_prop=r->meta.vertex_attr!=0;
    if(!lookup_route(r->node,&r->meta,g,vid,&route)) GUARD_ERROR("missing vertex");
    v->hot=g->current;
    g->text_root=NULL;
    g->inline_prop=false;
    v->vid=vid;
    /* The route was checked against this snapshot. Defer all property
     * work, including old-root resolution, until an attribute is read. */
    /* On a tagged slot only fields surviving copy_tail / KEEP_SCALAR
     * are valid across every snapshot. No candidate VM test can prove
     * a different property. Respect the explicit heap-only mode. */
    if(invalidated(v->root.tid)){v->visible=g->enabled;return v;}
    v->visible=visible_block(g,&g->vertex_map,ItemPointerGetBlockNumber(&v->root.tid));
    if(!v->visible) (void)gx_slot(db,v);
    return v;
}

/* For locality only. Never dereference a sorted TID without gx_attr's
 * original VID, label, VM and snapshot checks. */
uint64
gx_tid(GDatabase *db,int64 vid)
{
    ItemPointer tid=&gx_root(db,vid)->root.tid;
    return ((uint64)ItemPointerGetBlockNumber(tid)<<16) | (ItemPointerGetOffsetNumber(tid)&ROOT_OFFSET);
}

int
gx_label(GDatabase *db,int64 vid)
{
    return gx_root(db,vid)->root.label;
}

Datum
gx_attr(GDatabase *db,int64 vid,int att,Oid type,bool *null)
{
    GRoot *v=gx_root(db,vid);
    const char *q=v->root.tail;
    unsigned tag=g16(q);
    if(v->visible){
        if(db->r.meta.vertex_attr==att && type==INT8OID &&
           (!invalidated(v->root.tid) || (v->root.tid.ip_posid&KEEP_SCALAR))){
            db->info->storage.vertex_inline++;
            *null=v->hot.isnull;
            return Int64GetDatum(v->hot.value);
        }
        if(tag && ((type==INT8OID && (tag&0x3fff)==att) ||
              (type==TEXTOID && ((g16(q+2)==att && (unsigned char)q[6]!=254) ||
                                (g16(q+4)==att && (unsigned char)q[7]!=254))))){
            db->info->storage.vertex_inline++;
            return tail_attr(q,att,null);
        }
    }
    return slot_getattr(gx_slot(db,v),att,null);
}

/* Choose only complete, ordinary integer B-tree indexes on a seed attribute.
 * Graph edges never use a relational key search. */
static int64 *
gx_find_seeds(GDatabase *db,int att,int64 key,int label,int *count,int text_att,const char *expected,bool index_only)
{
    Relation heap=db->r.vertex,idx=NULL;
    bool all=att==0 && label<0;
    List *indexes;
    ListCell *lc;
    int field=att?att:db->latt;
    int cap=16;
    int64 *result=palloc(cap*sizeof(int64));
    ScanKeyData sk;
    TableScanDesc seq=NULL;
    IndexScanDesc scan=NULL;
    TupleTableSlot *slot=table_slot_create(heap,NULL);
    Oid type=TupleDescAttr(RelationGetDescr(heap),field-1)->atttypid;
    size_t expected_bytes=expected?strlen(expected):0;
    *count=0;
    if(type!=INT4OID && type!=INT8OID) GUARD_ERROR("expected an integer seed");
    ScanKeyInit(&sk,field,BTEqualStrategyNumber,type==INT4OID?F_INT4EQ:F_INT8EQ,
                Int64GetDatum(att?key:label));
    if(!all && db->seed_att==field) idx=db->seed_index;
    indexes=all || idx?NIL:RelationGetIndexList(heap);
    foreach(lc,indexes){
        Relation ind=index_open(lfirst_oid(lc),AccessShareLock);
        Form_pg_index i=ind->rd_index;
        if(ind->rd_rel->relam==BTREE_AM_OID && i->indisvalid && i->indisready &&
           i->indislive && i->indkey.values[0]==field &&
           ind->rd_opfamily[0]==INTEGER_BTREE_FAM_OID && RelationGetIndexPredicate(ind)==NIL){
            idx=ind;
            if(!db->seed_index){
                db->seed_att=field;
                db->seed_index=idx;
            }
            break;
        }
        index_close(ind,AccessShareLock);
    }
    if(index_only && !idx){
        ExecDropSingleTupleTableSlot(slot);
        pfree(result);
        return NULL;
    }
    if(idx){
        sk.sk_attno=1;
        scan=index_beginscan(heap,idx,GetActiveSnapshot(),NULL,1,0);
        index_rescan(scan,&sk,1,NULL,0);
        db->info->index_seeds++;
    }else{
        seq=table_beginscan(heap,GetActiveSnapshot(),all?0:1,all?NULL:&sk);
        db->info->heap_scans++;
    }
    while(idx?index_getnext_slot(scan,ForwardScanDirection,slot):
              table_scan_getnextslot(seq,ForwardScanDirection,slot)){
        bool null;
        Datum d;
        CHECK_FOR_INTERRUPTS();
        db->info->seed_rows++;
        /* Keys can overlap across labels. Reject unrelated rows while
         * the visible tuple is already in hand. Keep gvertex's checks. */
        if(att && label>0){
            Datum raw=slot_getattr(slot,db->latt,&null);
            if(null || DatumGetInt32(raw)!=label) continue;
        }
        if(text_att){
            Datum raw=slot_getattr(slot,text_att,&null);
            bool same=false;
            if(!null){
                text *s=DatumGetTextPP(raw);
                same=VARSIZE_ANY_EXHDR(s)==expected_bytes &&
                     !memcmp(VARDATA_ANY(s),expected,expected_bytes);
                if((Pointer)s!=DatumGetPointer(raw)) pfree(s);
            }
            if(!same){db->info->seed_rejects++;continue;}
        }
        d=slot_getattr(slot,db->vatt,&null);
        if(null) GUARD_ERROR("invalid seed key");
        if(index_only && *count>=256){
            index_endscan(scan);
            if(idx!=db->seed_index) index_close(idx,AccessShareLock);
            ExecDropSingleTupleTableSlot(slot);
            pfree(result);
            return NULL;
        }
        if(*count==cap){
            if(cap>MaxAllocSize/(2*sizeof(int64))) GUARD_ERROR("too many seeds");
            cap*=2;
            result=repalloc(result,cap*sizeof(int64));
        }
        result[(*count)++]=DatumGetInt64(d);
    }
    if(idx){index_endscan(scan);if(idx!=db->seed_index) index_close(idx,AccessShareLock);}
    else table_endscan(seq);
    ExecDropSingleTupleTableSlot(slot);
    return result;
}

int64 *
gx_seeds(GDatabase *db,int att,int64 key,int label,int *count,int text_att,const char *expected)
{
    return gx_find_seeds(db,att,key,label,count,text_att,expected,false);
}

int64 *
gx_index_seeds(GDatabase *db,int att,int64 key,int label,int *count)
{
    return gx_find_seeds(db,att,key,label,count,0,NULL,true);
}

/* Cost probes have the same visibility rules as expansion. Do not allocate
 * an array proportional to a hub just to sample its degree. */
int
gx_degree(GDatabase *db,int64 vid,int kind,int dir,int cap)
{
    Reader *r=&db->r;
    Iter *it=&db->it;
    int count=0;
    MemoryContext old=MemoryContextSwitchTo(db->owner);
    db->last=0;r->stats.project=false;r->prop=0;
    reset_iter(r,it,vid,kind,dir);
    MemoryContextSwitchTo(old);
    while(count<cap && stream_next(&it->stream,&it->item)){
        Adj *a=&it->item;
        if(dir==2 && (a->td&1) && a->neighbor==vid) continue;
        if(!graph_vm_hit(&r->edges,&a->root)) edge_fetch(it,a);
        count++;
        if(!(count&255)) CHECK_FOR_INTERRUPTS();
    }
    stream_free(&it->stream);
    db->info->storage.arcs+=count;
    return count;
}

/* A cursor owns the decoded page. No buffer lock or projection state spans
 * a recursive call to another pattern. Share the visibility checks with
 * materialized expansion, including fallback for non-covering edge types. */
static inline bool
gx_read_one(GDatabase *db,Iter *it,int kind,bool project,bool direct,GEdge *v)
{
    Reader *r=&db->r;
    int dir=it->dir;
    int64 vid=it->vid;
    while(stream_next(&it->stream,&it->item)){
        Adj *a=&it->item;
        if(dir==2 && (a->td&1) && a->neighbor==vid) continue;
        if(direct){
            uint64 before=r->edges.hits;
            edge_value(it,a,NULL);
            db->info->storage.edge_inline+=r->edges.hits-before;
        }else if(project){
            r->edges.fetches++;
            edge_fetch(it,a);
        }else if(!graph_vm_hit(&r->edges,&a->root)) edge_fetch(it,a);
        v->root=a->root;
        v->id=a->eid;
        v->src=a->td&1?a->neighbor:vid;
        v->dst=a->td&1?vid:a->neighbor;
        v->kind=kind;
        v->value=it->value;
        v->loaded=project;
        v->null=!project || it->prop_null;
        return true;
    }
    return false;
}

struct GArcCursor {
    GArcCursor *next;
    GDatabase *db;
    int kind,attr;
    bool direct;
    Iter it;
};

GArcCursor *
gx_cursor_open(GDatabase *db,int64 vid,int kind,int dir,int attr,int64 target)
{
    GArcCursor *c=db->idle;
    Reader *r=&db->r;
    if(c) db->idle=c->next;
    else c=MemoryContextAllocZero(db->owner,sizeof(*c));
    c->db=db;c->kind=kind;c->attr=attr;
    c->direct=attr>0 && attr==(coverage(&r->meta)>>16);
    db->last=0;
    r->stats.project=c->direct;
    reset_iter(r,&c->it,vid,kind,dir);
    if(target){
        stream_rewind(&c->it.stream,target);
        db->info->seeks++;
    }
    db->info->streams++;
    return c;
}
bool
gx_cursor_next(GArcCursor *c,GEdge *edge)
{
    Reader *r=&c->db->r;
    bool ok;
    if(!(c->db->info->storage.arcs&255)) CHECK_FOR_INTERRUPTS();
    r->prop=c->attr;
    r->stats.project=c->direct;
    r->vertices.projection=c->direct?&r->stats:NULL;
    ok=gx_read_one(c->db,&c->it,c->kind,c->attr!=0,c->direct,edge);
    r->vertices.projection=NULL;
    r->prop=0;
    if(ok) c->db->info->storage.arcs++;
    return ok;
}
void
gx_cursor_close(GArcCursor *c)
{
    stream_free(&c->it.stream);
    c->next=c->db->idle;
    c->db->idle=c;
}
/* Dynamic properties are projected only on demand. Resolve by the TID
 * carried by the arc. A new/updated edge can have a different heap root
 * after a write barrier; reacquire its reference through the adjacency. */
Jsonb *
gx_edge_json(GDatabase *db,GEdge *edge,int att,bool writing)
{
    Reader *r=&db->r;
    ItemPointerData tid=edge->root;
    bool again=false,dead=false,z;
    Datum data;
    Jsonb *result;
    int64 keys[4]={edge->src,edge->dst,edge->id,edge->kind};
    if(writing || !ItemPointerIsValid(&tid)){
        GArcCursor *c=gx_cursor_open(db,edge->src,edge->kind,0,0,edge->dst);
        GEdge next;
        ItemPointerSetInvalid(&tid);
        while(gx_cursor_next(c,&next) && next.dst==edge->dst){
            if(next.id==edge->id){tid=next.root;break;}
        }
        gx_cursor_close(c);
        if(!ItemPointerIsValid(&tid)) GUARD_ERROR("missing edge after write");
    }
    table_index_fetch_reset(r->scan);
    if(!table_index_fetch_tuple(r->scan,&tid,GetActiveSnapshot(),r->slot,&again,&dead) || again || dead)
        GUARD_ERROR("edge property root not uniquely visible");
    for(int i=0;i<4;i++){
        data=slot_getattr(r->slot,r->keys[i],&z);
        if(z || (i==3?DatumGetInt32(data):DatumGetInt64(data))!=keys[i])
            GUARD_ERROR("edge property key mismatch");
    }
    data=slot_getattr(r->slot,att,&z);
    result=z?NULL:DatumGetJsonbPCopy(data);
    ExecClearTuple(r->slot);
    r->stats.checks++;
    return result;
}

GEdge *
gx_expand(GDatabase *db,int64 vid,int kind,int dir,int attr,int *n)
{
    Reader *r=&db->r;
    Iter *it=&db->it;
    int cap=8;
    GEdge *edges=palloc(cap*sizeof(*edges));
    bool project=attr>0;
    bool direct=project && attr==(coverage(&r->meta)>>16);
    r->prop=attr;
    r->vertices.projection=direct?&r->stats:NULL;
    r->stats.project=direct;
    db->last=0;
    {
        MemoryContext old=MemoryContextSwitchTo(db->owner);
        reset_iter(r,it,vid,kind,dir);
        MemoryContextSwitchTo(old);
    }
    *n=0;
    for(;;){
        if(*n==cap){
            if(cap>MaxAllocSize/(2*sizeof(*edges))) GUARD_ERROR("too many edges");
            cap*=2;
            edges=repalloc(edges,cap*sizeof(*edges));
        }
        if(!(*n&255)) CHECK_FOR_INTERRUPTS();
        if(!gx_read_one(db,it,kind,project,direct,edges+*n)) break;
        (*n)++;
    }
    stream_free(&it->stream);
    r->vertices.projection=NULL;
    r->prop=0;
    db->info->storage.arcs+=*n;
    return edges;
}

void
gx_read_stats(GDatabase *db,ExpandStats *s)
{
    Reader *r=&db->r;
    s->routes+=r->stats.node_visits;
    s->dense+=r->stats.dense_visits;
    s->xd+=r->stats.xd_visits;
    s->leaves+=r->stats.leaves;
    s->edge_heap+=r->stats.checks;
}

void
gx_close(GDatabase *db)
{
    gx_read_stats(db,&db->info->storage);
    if(db->seed_index) index_close(db->seed_index,AccessShareLock);
    close_reader(&db->r,"GraphExpandPipeline",NULL);
}
#include "range.inc"

/* Pull one endpoint per legal fixed-length trail. Retain the iterators,
 * not a materialized array of neighbors at every level. */
struct GTrailCursor {
    GDatabase *db;
    int n,depth;
    int *types,*dirs;
    Iter *frames;
    const uint64 *ids;
    Route *routes;
    int filled,pos;
};

GTrailCursor *
gx_trail_open(GDatabase *db,int n,int *types,int *dirs)
{
    GTrailCursor *c=palloc0(sizeof(*c));
    c->db=db;c->n=n;c->types=types;c->dirs=dirs;
    c->frames=palloc0(sizeof(Iter)*n);
    db->last=0;
    db->r.prop=0;
    return c;
}

void
gx_trail_stage(GTrailCursor *c,const uint64 *ids,int n)
{
    Reader *r=&c->db->r;
    int i=0;
    if(c->pos!=c->filled || n<=0 || n>256 || r->vertices.text_root || r->vertices.inline_prop)
        GUARD_ERROR("invalid route batch");
    if(!c->routes) c->routes=palloc(256*sizeof(Route));
    c->pos=0;c->filled=n;c->ids=ids;
    while(i<n){
        i+=lookup_sorted_routes(r->node,&r->meta,&r->vertices,ids+i,n-i,c->routes+i);
        c->db->info->route_blocks++;
    }
    c->db->info->route_keys+=n;
}

void
gx_trail_begin(GTrailCursor *c,int64 id)
{
    c->depth=0;
    if(c->pos<c->filled){
        Reader *r=&c->db->r;
        Iter *it=c->frames;
        if(c->ids[c->pos]!=(uint64)id) GUARD_ERROR("route batch order mismatch");
        it->reader=r;it->vid=id;it->dir=c->dirs[0];
        r->stats.filter_type=c->types[0];r->stats.filter_dir=it->dir;
        stream_init(&it->stream,&r->xd,&r->ds,id,c->routes+c->pos++,c->types[0],it->dir,&r->stats);
    }else reset_iter(&c->db->r,c->frames,id,c->types[0],c->dirs[0]);
}

int64
gx_trail_next(GTrailCursor *c)
{
    while(c->depth>=0){
        int i,at=c->depth;
        Iter *frame=c->frames+at;
        if(!advance(frame)){
            stream_free(&frame->stream);
            c->depth--;
            continue;
        }
        c->db->info->storage.arcs++;
        for(i=0;i<at;i++) if(c->frames[i].item.eid==frame->item.eid) break;
        if(i<at) continue;
        if(at+1==c->n) return frame->item.neighbor;
        c->depth++;
        reset_iter(&c->db->r,frame+1,frame->item.neighbor,c->types[at+1],c->dirs[at+1]);
    }
    return 0;
}
