/* A projection is a barrier. Aggregate while streaming MATCH, and keep
 * only K rows for ORDER BY ... LIMIT. Row ownership follows stage lifetime. */
struct GGroup {
    uint32 hash;
    GV *v,*seen;
    int64 *samples;
    GGroup *next;
};
static int growcmp(GRow *a,GRow *b,GStage *s)
{
    for(int i=0;i<s->nsort;i++){
        int d=gcmp(a->order[i],b->order[i]);
        if(d) return d*s->dir[i];
    }
    return (a->seq>b->seq)-(a->seq<b->seq);
}
static int gsortcmp(const void *a,const void *b,void *arg)
{
    return growcmp(*(GRow *const *)a,*(GRow *const *)b,arg);
}
static void gassign(GQuery *q,GStage *s,GV *v)
{
    for(int i=0;i<s->n;i++) q->env[s->cols[i].slot]=v[i];
}
static void gready(GQuery *q,GOutput *o,GV *values)
{
    GStage *s=o->stage;
    GV order[GX_MAX];
    GRow row={.v=values,.order=order,.seq=o->seq++};
    GRow *dest;
    int at;
    bool replace=o->n==s->limit;
    MemoryContext old;
    if(!s->limit) return;
    gassign(q,s,values);
    if(o->sink){
        q->info->forwarded++;
        gaccept(q,o->sink);
        return;
    }
    if(s->n!=s->nout) for(int j=0;j<s->nout;j++){
        GColumn *c=s->cols+j;
        if(c->agg==AG_DERIVED) values[j]=q->env[c->slot]=geval(q,c->expr);
    }
    if(s->where && !gx_true(geval(q,s->where))) return;
    for(int i=0;i<s->nsort;i++) order[i]=geval(q,s->sort[i]);
    if(o->n==s->limit && growcmp(&row,o->rows[o->worst],s)>=0) return;
    old=MemoryContextSwitchTo(o->ctx);
    if(o->n==s->limit){
        at=o->worst;
        dest=o->rows[at];
        if(dest->arena) MemoryContextReset(dest->arena);
    }else{
        if(o->n==o->cap){
            gxneed(o->cap<MaxAllocSize/(2*sizeof(GRow *)),"too many output rows");
            o->cap*=2;
            o->rows=repalloc(o->rows,sizeof(GRow *)*o->cap);
        }
        at=o->n++;
        dest=o->rows[at]=gxnew(GRow,1);
        if(s->limit>0 && s->limit<=4096)
            dest->arena=AllocSetContextCreate(o->ctx,"pgadj TopK row",ALLOCSET_SMALL_SIZES);
    }
    if(dest->arena) MemoryContextSwitchTo(dest->arena);
    dest->seq=row.seq;
    dest->v=gxnew(GV,s->n);
    for(int i=0;i<s->n;i++) dest->v[i]=gcopy(values[i]);
    if(s->nsort){
        dest->order=gxnew(GV,s->nsort);
        for(int i=0;i<s->nsort;i++) dest->order[i]=gcopy(order[i]);
    }
    if(s->limit>0 && s->nsort){
        /* Worst-first binary heap. Sequence number is the stable tie-break.
         * Moving pointers never invalidates row-local memory contexts. */
        if(replace){
            q->info->heap_updates++;
            while(at<o->n/2){
                int child=2*at+1;
                if(child+1<o->n && growcmp(o->rows[child],o->rows[child+1],s)<0) child++;
                if(growcmp(dest,o->rows[child],s)>=0) break;
                o->rows[at]=o->rows[child];at=child;
            }
        }else{
            while(at>0){
                int parent=(at-1)/2;
                if(growcmp(dest,o->rows[parent],s)<=0) break;
                o->rows[at]=o->rows[parent];at=parent;
            }
        }
        o->rows[at]=dest;
        o->worst=0;
    }
    if(o->stream && o->n==s->limit){o->done=true;q->info->stops++;}
    MemoryContextSwitchTo(old);
}
static GGroup *ggroup(GQuery *q,GOutput *o,GV *vals,bool *created)
{
    GStage *s=o->stage;
    uint32 h=0;
    GGroup *g;
    MemoryContext old;
    for(int j=0;j<s->n;j++)
        if(!s->cols[j].agg) h=h*31u+ghash(vals[j]);
    if(!o->buckets){
        /* A proven unique producer never allocates a DISTINCT table.
         * A global aggregate only ever needs one bucket. */
        o->nbuckets=1;
        for(int i=0;i<s->n;i++)
            if(!s->cols[i].agg){o->nbuckets=16384;break;}
        o->buckets=MemoryContextAllocZero(o->ctx,sizeof(GGroup *)*o->nbuckets);
    }
    for(g=o->buckets[h%o->nbuckets];g;g=g->next){
        int i;
        if(g->hash!=h) continue;
        for(i=0;i<s->n;i++)
            if(!s->cols[i].agg && gcmp(g->v[i],vals[i])) break;
        if(i==s->n){*created=false;return g;}
    }
    old=MemoryContextSwitchTo(o->ctx);
    *created=true;
    g=gxnew(GGroup,1);
    g->hash=h;
    g->next=o->buckets[h%o->nbuckets];o->buckets[h%o->nbuckets]=g;
    g->v=gxnew(GV,s->n);
    if(s->aggregate) g->seen=gxnew(GV,s->n);
    for(int j=0;j<s->n;j++){
        GColumn *c=s->cols+j;
        if(!c->agg) g->v[j]=gcopy(vals[j]);
        else{
            if(c->agg==AG_COUNT || c->agg==AG_SUM) g->v[j]=gint(0);
            if(c->agg==AG_AVG && !g->samples) g->samples=gxnew(int64,s->n);
            if(c->agg==AG_COLLECT) g->v[j]=glist(GLIST,4);
            if(c->expr->distinct) g->seen[j]=glist(GLIST,4);
        }
    }
    o->ngroups++;
    q->info->groups++;
    MemoryContextSwitchTo(old);
    return g;
}
static bool gtop_worse(GQuery *q,GStage *s,GRow *worst)
{
    int cmp=gcmp(geval(q,s->leading),worst->order[0])*s->dir[0];
    if(cmp || !pgadj_frontier_paths) return cmp>0;
    for(int i=1;i<s->nsort;i++){
        GExpr *key=s->sort[i];
        if(key->op!=X_PROP || key->a[0]->op!=X_VAR ||
           key->a[0]->slot>=s->cols[0].slot) return false;
        cmp=gcmp(geval(q,key),worst->order[i])*s->dir[i];
        if(cmp) return cmp>0;
    }
    return false;
}
static void gaccept(GQuery *q,GOutput *o)
{
    GStage *s=o->stage;
    GV v[GX_MAX];
    MemoryContext old=MemoryContextSwitchTo(q->tmp);
    gcheck(q);
    /* A strictly worse first key cannot enter a full TopK. On a tie
     * we must still evaluate all remaining sort keys. */
    if(s->leading && o->n==s->limit &&
       gtop_worse(q,s,o->rows[o->worst])){
        q->info->pruned++;
        MemoryContextSwitchTo(old);
        MemoryContextReset(q->tmp);
        return;
    }
    for(int i=0;i<s->n;i++){
        GColumn *c=s->cols+i;
        if(c->late){
            v[i]=q->env[c->expr->a[0]->slot];
            q->info->deferred++;
        }else if(c->share){v[i]=v[c->share-1];q->info->common++;}
        else if(c->window) v[i]=c->window[q->offset];
        else if(c->agg==AG_DERIVED) v[i]=gnull();
        else if(!c->agg) v[i]=geval(q,c->expr);
        else v[i]=c->expr->star?gint(1):geval(q,c->expr->a[0]);
    }
    if(s->aggregate || s->distinct){
        bool created;
        GGroup *g=ggroup(q,o,v,&created);
        if(!s->aggregate){
            /* The fused consumer resets row scratch. Its inputs must
             * belong to the group, not the caller's expression arena. */
            if(created) gready(q,o,o->sink?g->v:v);
        }else{
            MemoryContextSwitchTo(o->ctx);
            for(int i=0;i<s->n;i++){
                GColumn *c=s->cols+i;
                GV *acc=g->v+i;
                if(!c->agg || !v[i].tag) continue;
                if(c->expr->distinct && !(o->unique_slot && !c->expr->star &&
                   c->expr->a[0]->op==X_VAR && c->expr->a[0]->slot+1==o->unique_slot)){
                    if(gcontains(g->seen[i].l,v[i])) continue;
                    gappend(g->seen[i].l,gcopy(v[i]));
                }
                switch(c->agg){
                    case AG_COUNT:acc->i++;break;
                    case AG_AVG:{
                        double x=gdbl(v[i]);
                        int64 n=++g->samples[i];
                        *acc=greal(n==1?x:acc->d+(x-acc->d)/n);
                        break;
                    }
                    case AG_SUM:*acc=gbinary("+",*acc,v[i]);break;
                    case AG_MAX:if(!acc->tag || gcmp(*acc,v[i])<0) *acc=gcopy(v[i]);break;
                    case AG_MIN:if(!acc->tag || gcmp(*acc,v[i])>0) *acc=gcopy(v[i]);break;
                    case AG_HEAD:if(!acc->tag) *acc=gcopy(v[i]);break;
                    case AG_COLLECT:gappend(acc->l,gcopy(v[i]));break;
                }
            }
        }
    }else gready(q,o,v);
    MemoryContextSwitchTo(old);
    MemoryContextReset(q->tmp);
}
#include "gx_frontier.inc"
#include "gx_reduce.inc"
#include "gx_factor.inc"
#include "gx_reachset.inc"
#include "gx_endpoints.inc"
#include "gx_distances.inc"
#include "gx_late.inc"
#include "gx_guard.inc"
/* Fuse adjacent operators on the bound slots. Keep any order/limit
 * barrier on the producer. Consumers that traverse, evaluate subqueries
 * or invoke arbitrary expressions still run after full materialization. */
static bool
gf_fusible(GStage *s,GStage *next)
{
    if(!pgadj_distinct_fusion || !s->distinct || s->aggregate || s->where ||
       s->nsort || s->skip || s->limit>=0 || next->nm || !next->aggregate)
        return false;
    for(int i=0;i<next->n;i++){
        GExpr *x=gb_arg(next->cols+i);
        if(!x || x->op==X_VAR || x->op==X_CONST) continue;
        if(x->op!=X_PROP || x->a[0]->op!=X_VAR) return false;
    }
    return true;
}

static GOutput *
goutput(MemoryContext ctx,GStage *s)
{
    GOutput *o=gxnew(GOutput,1);
    o->stream=s->limit>=0 && !s->nsort && !s->aggregate && !s->distinct;
    o->done=o->stream && !s->limit;
    o->ctx=ctx;o->stage=s;o->cap=32;o->rows=gxnew(GRow *,o->cap);
    gb_share(s);
    return o;
}

static GOutput *grun_pair(GQuery *q,GStage *s,GOutput *input,GStage *sink)
{
    MemoryContext ctx=AllocSetContextCreate(q->root,"pgadj projection",ALLOCSET_DEFAULT_SIZES);
    MemoryContext arena=AllocSetContextCreate(q->root,"pgadj stream",ALLOCSET_DEFAULT_SIZES);
    MemoryContext old=MemoryContextSwitchTo(ctx);
    bool reduced,alternate=false,reach=false,endpoints=false;
    uint64 arcs=q->info->storage.arcs,visits=q->info->storage.vertex_heap;
    uint64 estimate=q->info->estimate;
    int phase=q->info->stages+1;
    GOutput *o=goutput(ctx,s);
    q->batch=AllocSetContextCreate(ctx,"pgadj adjacency batch",ALLOCSET_DEFAULT_SIZES);
    q->cache=NULL;q->paired_keys=q->truth_bytes=0;
    o->multi=input && input->n>1;
    if(pgadj_late_topk && !q->writing) gi_late_plan(q,s);
    if(sink){
        o->sink=goutput(ctx,sink);
        if(s->n==1) o->sink->unique_slot=s->cols[0].slot+1;
        gop(q,"StreamDistinctAggregate");
    }
    MemoryContextSwitchTo(arena);
    gf_note(q," [#%d input=%d",phase,input?input->n:1);
    reduced=gf_product(q,o,input) || gf_reduce(q,o,input);
    if(!reduced && input && pgadj_distance_fusion) reach=gi_distances(q,o,input);
    if(!reduced && !input && s->membership) reach=gr_execute(q,o);
    if(!reduced && !reach && !input && pgadj_reach_sets)
        endpoints=ge_endpoints(q,o) || ge_distinct_aggregate(q,o);
    if(!reduced && !reach && !endpoints && !o->stream && !q->info->linear) alternate=gf_run(q,o,input);
    if(!reduced && !reach && !alternate && !endpoints){
        GTidBatch *batch=gb_columns(q,s,input);
        if(pgadj_endpoint_guard && input) gi_guard(q,s,input);
        MemoryContextReset(arena);
        for(int i=0;!o->done && i<(input?input->n:1);i++){
            if(batch){
                q->offset=i%batch->step;
                if(!q->offset) gb_window(q,batch,s,input,i);
            }
            if(input) gassign(q,input->stage,input->rows[i]->v);
            gfeed(q,o,0);
            MemoryContextReset(arena);
        }
    }
    if(sink){
        gf_note(q," streamed=" UINT64_FORMAT,o->seq);
        s=sink;
        o=o->sink;
    }
    if(s->aggregate && !reduced){
        if(!o->ngroups){
            bool all=true,created;
            for(int i=0;i<s->n;i++) if(!s->cols[i].agg) all=false;
            if(all) ggroup(q,o,NULL,&created);
        }
        for(int i=0;i<o->nbuckets;i++){
            for(GGroup *g=o->buckets[i];g;g=g->next){
                gcheck(q);
                gready(q,o,g->v);
                MemoryContextReset(arena);
            }
        }
    }
    if(s->nsort && o->n>1)
        qsort_arg(o->rows,o->n,sizeof(GRow *),gsortcmp,s);
    if(s->skip){
        int drop=Min(o->n,s->skip);
        o->n-=drop;
        memmove(o->rows,o->rows+drop,o->n*sizeof(GRow *));
    }
    if(s->late) gi_late_resolve(q,o);
    MemoryContextSwitchTo(old);
    gf_note(q," route=%s estimate=" UINT64_FORMAT " arcs=" UINT64_FORMAT
            " vertexHeap=" UINT64_FORMAT " output=%d]",
            reduced?"reduction":reach?(input?"distance-set":"reach-set"):endpoints?"endpoint-bfs":alternate?"frontier":o->stream?"limit":q->info->linear?"linear":"forward",
            q->info->estimate-estimate,q->info->storage.arcs-arcs,
            q->info->storage.vertex_heap-visits,o->n);
    {
        Size bytes=MemoryContextMemAllocated(ctx,true)+MemoryContextMemAllocated(arena,true);
        if(input) bytes+=MemoryContextMemAllocated(input->ctx,true);
        q->info->peak=Max(q->info->peak,bytes);
        q->info->materialized+=o->n;
    }
    MemoryContextDelete(arena);
    MemoryContextDelete(q->batch);q->cache=NULL;
    if(input) MemoryContextDelete(input->ctx);
    q->info->stages+=sink?2:1;
    return o;
}

static GOutput *grun(GQuery *q,GStage *s,GOutput *input)
{
    return grun_pair(q,s,input,NULL);
}
