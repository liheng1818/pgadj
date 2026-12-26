/* GraphExpand owns a single frozen reader across all depths of one seed. */
#include "access/relation.h"
#include "catalog/pg_namespace_d.h"
#include "catalog/pg_am_d.h"
#include "catalog/namespace.h"
#include "catalog/pg_inherits.h"
#include "parser/parse_func.h"
#include "utils/datum.h"
extern Datum pgadj_validate(PG_FUNCTION_ARGS);

struct GraphCursor {
    Reach walk;
    ReachMetrics bfs;
    const ExpandSpec *spec;
    ExpandStats *stats;
    MemoryContext row;
    Iter *stack[EXPAND_LIMIT];
    int top;
    uint64 seed,delivered;
    LiveMap map;
    bool props;
    uint64 previous_hits,previous_checks;
};

/* Match _signature and _bound, without invoking the SQL executor. */
static void
check_heaps(Oid id,Oid freeze,StringInfo sig)
{
    Relation rel=table_open(id,AccessShareLock);
    TupleDesc desc;
    TriggerDesc *tr;
    bool guard=false;
    if(rel->rd_rel->relam!=HEAP_TABLE_AM_OID || rel->rd_rel->relrowsecurity ||
       RelationGetNamespace(rel)==PG_CATALOG_NAMESPACE ||
       RelationGetNamespace(rel)==get_namespace_oid("pgadj",false) ||
       rel->rd_rel->relkind!=RELKIND_RELATION || rel->rd_rel->relpersistence!=RELPERSISTENCE_PERMANENT ||
       rel->rd_rel->relispartition || rel->rd_rel->relisshared ||
       has_superclass(id) || (has_subclass(id) && find_inheritance_children(id,NoLock)!=NIL))
        GUARD_ERROR("unsupported heap");
    /* The catalog probes above may process relcache invalidations. A
     * relation reference pins the relation, not its old trigger array.
     * Borrow the descriptors only after the last catalog access. */
    desc=RelationGetDescr(rel);
    tr=rel->trigdesc;
    for(int i=0;tr && i<tr->numtriggers;i++){
        Trigger *t=&tr->triggers[i];
        if(!strcmp(t->tgname,"pgadj_frozen") && t->tgfoid==freeze &&
           t->tgtype==62 && t->tgenabled=='A') guard=true;
    }
    if(!guard)
        ereport(ERROR,(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
                       errmsg("pgadj: missing frozen guard"),
                       errdetail("Native binding: relation %u, expected freeze function %u, triggers %d.",
                                 id,freeze,tr?tr->numtriggers:0)));
    for(int i=0;i<desc->natts;i++){
        Form_pg_attribute a=TupleDescAttr(desc,i);
        appendStringInfo(sig,"%s%u/%d/%s/%u/%d/%c/%c/",sig->len?",":"",id,
                a->attnum,NameStr(a->attname),a->atttypid,a->atttypmod,
                a->attnotnull?'t':'f',a->attisdropped?'t':'f');
        if(a->attgenerated) appendStringInfoChar(sig,a->attgenerated);
        appendStringInfo(sig,"/%u",a->attcollation);
    }
    table_close(rel,NoLock);
}

/* Validate physical identities on every command. Reader and writer use
 * the same signatures, relation locks, trigger checks and binding AM. */
static void
validate_graph_binding(Datum *cols,GDml *binding)
{
    const int files[]={3,4,11,12,0,7,8};
    Oid v=DatumGetObjectId(cols[3]),e=DatumGetObjectId(cols[4]),freeze;
    ArrayType *ids;
    StringInfoData sig;
    if(v==e || DatumGetInt32(cols[5])<=0) GUARD_ERROR("invalid bound heap pair");
    freeze=LookupFuncName(list_make2(makeString("pgadj"),makeString("_freeze")),0,NULL,false);
    initStringInfo(&sig);
    check_heaps(Min(v,e),freeze,&sig);
    check_heaps(Max(v,e),freeze,&sig);
    if(strcmp(sig.data,TextDatumGetCString(cols[15]))) GUARD_ERROR("changed heap layout");
    ids=DatumGetArrayTypeP(cols[14]);
    if(ARR_NDIM(ids)!=1 || ARR_HASNULL(ids) || ARR_DIMS(ids)[0]!=lengthof(files))
        GUARD_ERROR("invalid file set");
    for(int i=0;i<lengthof(files);i++){
        /* A writer can commit a new generation while check_heaps waits.
         * Do not follow a newer binding with an older MVCC snapshot. */
        Relation rel=try_relation_open(DatumGetObjectId(cols[files[i]]),AccessShareLock);
        if(!rel)
            ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                           errmsg("pgadj: graph generation no longer available"),
                           errhint("Retry the transaction using a fresh snapshot.")));
        if(rel->rd_locator.relNumber!=((Oid *)ARR_DATA_PTR(ids))[i])
            GUARD_ERROR("physical file identity changed");
        relation_close(rel,NoLock);
    }
    for(int i=0;i<2;i++){
        LOCAL_FCINFO(fc,10);
        Datum vals[]={cols[11+i],cols[1],cols[2],Int32GetDatum(i?EDGE_BIND:VERTEX_BIND),
                      cols[3+i],cols[5],cols[6],cols[9],cols[10],cols[13]};
        InitFunctionCallInfoData(*fc,NULL,10,InvalidOid,NULL,NULL);
        for(int j=0;j<10;j++){
            fc->args[j].value=vals[j];
            fc->args[j].isnull=false;
        }
        pgadj_validate(fc);
    }
    if(binding)
        *binding=(GDml){v,e,DatumGetObjectId(cols[11]),DatumGetObjectId(cols[12]),
                        DatumGetObjectId(cols[0]),DatumGetObjectId(cols[7]),DatumGetObjectId(cols[8]),
                        DatumGetInt64(cols[1]),DatumGetInt64(cols[2]),.ready=true};
}

void
pgadj_write_binding(Datum graph,GDml *binding)
{
    Datum cols[16];
    pgadj_named_binding(graph,cols);
    validate_graph_binding(cols,binding);
}

static void
native_reader(Reader *r,const ExpandSpec *spec,GDml *binding)
{
    Snapshot snap=GetActiveSnapshot();
    Datum cols[16];
    Oid v=spec->heap,e=spec->edges;
    if(!snap || snap->snapshot_type!=SNAPSHOT_MVCC || snap->takenDuringRecovery || IsolationIsSerializable())
        ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                       errmsg("pgadj: frozen traversal requires a primary, non-serializable MVCC snapshot")));
    pgadj_native_binding(spec->generation,cols);
    if(v!=DatumGetObjectId(cols[3]) || e!=DatumGetObjectId(cols[4]) || DatumGetInt32(cols[5])<=0)
        GUARD_ERROR("stale graph binding");
    validate_graph_binding(cols,binding);
    bind_reader(r,cols,true);
    if(spec->edge_value) require_property(r);
}

static void
push_step(GraphCursor *c,int depth,uint64 id)
{
    const ExpandStep *step=&c->spec->step[c->spec->steps==1?0:depth];
    if(!c->stack[depth]) c->stack[depth]=palloc0(sizeof(Iter));
    reset_iter(&c->walk.r,c->stack[depth],id,step->type,step->dir);
    c->top=depth;
}

GraphCursor *
pgadj_expand_begin(const ExpandSpec *spec,int64 id,int mode,ExpandStats *stats)
{
    GraphCursor *c=palloc0(sizeof(*c));
    Reach *s=&c->walk;
    TupleDesc desc;
    c->spec=spec;
    c->seed=id;
    c->stats=stats;
    stats->opens++;
    c->row=AllocSetContextCreate(CurrentMemoryContext,"pgadj expand projection",ALLOCSET_SMALL_SIZES);
    native_reader(&s->r,spec,NULL);
    if(id<=0 || id>s->r.meta.marker) GUARD_ERROR("invalid graph seed");
    desc=RelationGetDescr(s->r.vertex);
    for(int i=0;i<spec->ncols;i++){
        int k=spec->attr[i];
        if(k>0){
            if(k>desc->natts || TupleDescAttr(desc,k-1)->attisdropped ||
               TupleDescAttr(desc,k-1)->atttypid!=spec->result[i])
                GUARD_ERROR("invalid graph projection");
            c->props=true;
        }else if(spec->result[i]!=INT8OID || k<EXPAND_LENGTH || k==0)
            GUARD_ERROR("invalid traversal output");
    }
    if(spec->reach){
        s->kind=spec->step[0].type;
        s->dir=spec->step[0].dir;
        s->limit=spec->hi;
        s->path=mode;
        s->metrics=&c->bfs;
        start_queue(s,&id,1);
        c->delivered=s->tail;
        s->r.stats.key_batches=s->kind==(coverage(&s->r.meta)&65535);
    }else push_step(c,0,id);
    return c;
}

static bool
tail_covers(const ExpandSpec *spec,const char *q)
{
    unsigned tag=g16(q);
    if(!tag) return false;
    for(int i=0;i<spec->ncols;i++){
        int k=spec->attr[i];
        if(k<=0) continue;
        if(k==(tag&0x3fff) && spec->result[i]==INT8OID) continue;
        if(spec->result[i]==TEXTOID){
            if(k==g16(q+2) && (unsigned char)q[6]!=254) continue;
            if(k==g16(q+4) && (unsigned char)q[7]!=254) continue;
        }
        return false;
    }
    return true;
}

static Datum
tail_attr(const char *q,int k,bool *null)
{
    if(k==(g16(q)&0x3fff)){
        int64 value;
        *null=(g16(q)&0x8000)!=0;
        memcpy(&value,q+8,sizeof(value));
        return Int64GetDatum(value);
    }else{
        unsigned off=k==g16(q+2)?0:1;
        unsigned len=(unsigned char)q[6+off];
        unsigned start=off && (unsigned char)q[6]<254?(unsigned char)q[6]:0;
        *null=len==255;
        return *null?(Datum)0:PointerGetDatum(cstring_to_text_with_len(q+16+start,len));
    }
}

/* A label on the last node of a bounded segment filters output, not
 * intermediate vertices. A label in a fixed chain filters that step. */
static bool
endpoint(GraphCursor *c,uint64 id,int label,bool emit,TupleTableSlot *out)
{
    Reader *r=&c->walk.r;
    HeapGate *g=&r->vertices;
    Route route={0};
    VertexRoot root;
    TupleTableSlot *slot=NULL;
    bool covered_row;
    if(!label && (!emit || !c->props)) return true;
    g->text_root=&root;
    if(!lookup_route(r->node,&r->meta,g,id,&route)) GUARD_ERROR("unbound endpoint");
    g->text_root=NULL;
    covered_row=emit && c->props && g->enabled && tail_covers(c->spec,root.tail);
    if((emit && c->props && !covered_row) || (!invalidated(root.tid) && !graph_vm_hit(g,&root.tid))){
        slot=fetch_vertex_slot(g,root.tid,id,root.label);
        c->stats->vertex_heap++;
    }
    if(label && root.label!=label) return false;
    if(emit && c->props){
        MemoryContext old=MemoryContextSwitchTo(c->row);
        if(!slot) c->stats->vertex_inline++;
        for(int i=0;i<c->spec->ncols;i++){
            int k=c->spec->attr[i];
            if(k>0){
                bool *null=&out->tts_isnull[i];
                out->tts_values[i]=slot?slot_getattr(slot,k,null):tail_attr(root.tail,k,null);
            }
        }
        MemoryContextSwitchTo(old);
    }
    return true;
}

static bool
trail_next(GraphCursor *c,TupleTableSlot *out)
{
    const ExpandSpec *spec=c->spec;
    while(c->top>=0){
        int depth=c->top+1;
        int k=spec->steps==1?0:c->top;
        Iter *it=c->stack[c->top];
        uint64 id;
        bool repeat=false,emit,match;
        /* Each suspended stream shares the reader but owns its cursor. */
        c->walk.r.stats.filter_type=spec->step[k].type;
        c->walk.r.stats.filter_dir=spec->step[k].dir;
        if(!advance(it)){
            c->top--;
            continue;
        }
        for(int i=0;i<c->top;i++)
            if(it->item.eid==c->stack[i]->item.eid){repeat=true;break;}
        if(repeat){c->stats->rejected++;continue;}
        id=it->item.neighbor;
        emit=depth>=spec->lo && (!spec->exclude || id!=c->seed);
        match=endpoint(c,id,spec->step[k].label,emit,out);
        if(!match && spec->steps>1) continue;
        if(depth<spec->hi) push_step(c,depth,id);
        if(!emit || !match) continue;
        for(int i=0;i<spec->ncols;i++){
            int attr=spec->attr[i];
            if(attr>0) continue;
            out->tts_isnull[i]=attr==EXPAND_PROPERTY && it->prop_null;
            out->tts_values[i]=Int64GetDatum(attr==EXPAND_PROPERTY?it->value:
                                            attr==EXPAND_LENGTH?(int64)depth:(int64)id);
        }
        return true;
    }
    return false;
}

/* Drain only one stream fragment at a time. New endpoints are already in
 * the frontier FIFO. Emit this suffix before advancing/sorting the layer.
 * No buffer, iterator pointer or projected tuple is stored in the queue. */
static inline bool
reach_fragment(Reach *s,LiveMap *map,ExpandStats *stats)
{
    Iter *it=&s->it;
    Reader *r=reach_reader(s);
    uint64 before=s->tail;
    while(before==s->tail){
        const Adj *batch;
        unsigned len;
        if(!s->active && !next_source(s)) return false;
        len=stream_batch(&it->stream,&batch);
        if(!len){
            s->active=false;
            continue;
        }
        stats->batches++;
        if(!batch){
            const uint64 *words=it->stream.cursor.words+it->stream.raw_start;
            unsigned td=it->stream.raw_td;
            uint64 prev=0;
            stats->packed+=len;
            for(unsigned j=0;j<len;j++){
                uint64 v=visible_short_key(it,words+j,td,&prev,map);
                if(v) enqueue(s,v);
            }
        }else{
            for(unsigned j=0;j<len;j++){
                const Adj *a=batch+j;
                if(s->dir==2 && (a->td&1) && it->vid==a->neighbor) continue;
                if(!edge_visible(&r->edges,map,&a->root)) edge_fetch(it,a);
                enqueue(s,a->neighbor);
            }
        }
    }
    return true;
}

static bool
batch_next(GraphCursor *c,uint64 *id)
{
    Reach *s=&c->walk;
    if(c->delivered==s->tail && !reach_fragment(s,&c->map,c->stats))
        return false;
    *id=s->queue[c->delivered++];
    return true;
}


bool
pgadj_expand_pull(GraphCursor *c,TupleTableSlot *out)
{
    Reader *r=&c->walk.r;
    ExpandStats *s=c->stats;
    bool more;
    MemoryContextReset(c->row);
    if(c->spec->reach){
        uint64 id;
        more=batch_next(c,&id);
        if(more){
            out->tts_values[0]=Int64GetDatum(id);
            out->tts_isnull[0]=false;
        }
    }else more=trail_next(c,out);
    if(more) s->rows++;
    s->arcs+=(r->edges.hits-c->previous_hits)+(r->stats.checks-c->previous_checks);
    if(c->spec->edge_value) s->edge_inline+=r->edges.hits-c->previous_hits;
    s->edge_heap+=r->stats.checks-c->previous_checks;
    c->previous_hits=r->edges.hits;
    c->previous_checks=r->stats.checks;
    /* Flush even on a partial scan (e.g. LIMIT). */
    s->routes+=r->stats.node_visits; r->stats.node_visits=0;
    s->xd+=r->stats.xd_visits; r->stats.xd_visits=0;
    s->dense+=r->stats.dense_visits; r->stats.dense_visits=0;
    s->leaves+=r->stats.leaves; r->stats.leaves=0;
    s->ordered+=c->bfs.ordered; c->bfs.ordered=0;
    return more;
}

void
pgadj_expand_end(GraphCursor *c)
{
    for(int i=0;i<EXPAND_LIMIT && c->stack[i];i++) stream_free(&c->stack[i]->stream);
    pgadj_reach_close(&c->walk);
}
