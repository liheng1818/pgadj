typedef struct GEndpointOutput {
    GQuery *q;
    GOutput *out;
    GVertex *dst;
    bool unique;
} GEndpointOutput;

static bool
ge_emit(void *arg,const uint64 *ids,int n,int depth)
{
    GEndpointOutput *e=arg;
    for(int i=0;i<n;i++){
        gcheck(e->q);
        if(!gvertex(e->q,e->dst,ids[i])) continue;
        /* A single BFS already emits every VID once. Multiple seeds
         * still need a shared DISTINCT across the per-source sets. */
        if(e->unique) gready(e->q,e->out,&e->q->env[e->dst->slot]);
        else gaccept(e->q,e->out);
    }
    return false;
}

/* A non-null, unique vertex stream can contribute its cardinality to
 * any combination of count(*), count(v) and count(DISTINCT v). No other
 * expression or grouping key may observe the elided rows. */
static bool
ge_counts(GOutput *out)
{
    if(!out->sink) return false;
    for(int i=0;i<out->sink->stage->n;i++){
        GColumn *c=out->sink->stage->cols+i;
        GExpr *x=c->expr;
        if(c->agg!=AG_COUNT) return false;
        if(x->star){
            if(x->distinct) return false;
        }else if(x->a[0]->op!=X_VAR || x->a[0]->slot!=out->stage->cols[0].slot)
            return false;
    }
    return true;
}

/* A distinct, non-source endpoint of a 1..N trail always has a simple
 * shortest witness. Expanding only its first visit therefore preserves
 * the endpoint set. A higher lower bound, a path/edge projection, a
 * volatile predicate or a multiplicity-sensitive consumer needs trails. */
static bool
ge_endpoints(GQuery *q,GOutput *out)
{
    GStage *s=out->stage;
    GMatch *m;
    GPath *p;
    GExpr *test,*key;
    GVertex *src,*dst;
    GRel *r;
    int count;
    int64 *seeds;
    if(q->writing || !s->distinct || s->aggregate || s->nm!=1 || s->n!=1 ||
       s->nsort || s->skip || s->limit>=0 || s->where) return false;
    m=s->m[0];
    if(m->unwind || m->optional || m->n!=1) return false;
    p=m->p;
    if(p->n!=1 || p->shortest || p->slot>=0 || p->early) return false;
    src=p->v;dst=src+1;r=p->r;
    if(r->n!=1 || r->lo!=1 || r->hi<1 || r->hi>GX_DEPTH ||
       r->slot>=0 || r->predicate || !src->fresh || !dst->fresh ||
       !src->seek[0] || src->seek[1] || dst->n || src->anchors) return false;
    key=s->cols[0].expr;test=m->where;
    /* Both endpoints are bound non-null vertices in this inner MATCH. */
    if(pgadj_traversal_filters && test && test->op==X_NOT && test->n==1 &&
       test->a[0]->op==X_OP && gxstr(test->a[0]->name,"=")){
        GExpr *ne=gexpr(X_OP,2);
        ne->name="<>";ne->a=test->a[0]->a;test=ne;
    }
    if(!key || key->op!=X_VAR || key->slot!=dst->slot ||
       !test || test->op!=X_OP || !gxstr(test->name,"<>") || test->n!=2 ||
       test->a[0]->op!=X_VAR || test->a[1]->op!=X_VAR ||
       !((test->a[0]->slot==src->slot && test->a[1]->slot==dst->slot) ||
         (test->a[1]->slot==src->slot && test->a[0]->slot==dst->slot))) return false;
    /* Source expressions must be deterministic even on a budget fallback. */
    for(int j=0;j<src->n;j++) if(src->vals[j]->op!=X_CONST) return false;
    seeds=gseeds(q,src,0,&count);
    /* A relational key can hit many labels. Prove uniqueness only after
     * checking the complete bound source against the current snapshot. */
    {
        int matched=0;
        for(int i=0;i<count;i++)
            if(gvertex(q,src,seeds[i])) seeds[matched++]=seeds[i];
        count=matched;
    }
    for(int i=0;i<count;i++){
        GEndpointOutput emit={q,out,dst,count==1};
        bool direct=emit.unique && !dst->label && ge_counts(out);
        int n;
        n=gx_endpoints(q->db,seeds[i],r->types[0]->kind,r->dir,r->hi,direct?NULL:ge_emit,&emit);
        if(n<0){
            pfree(seeds);
            return false;
        }
        if(direct){
            bool created;
            GGroup *g=ggroup(q,out->sink,NULL,&created);
            for(int j=0;j<out->sink->stage->n;j++) g->v[j]=gint(n);
            q->info->counted+=n;
            gop(q,"UniqueCardinality");
        }
    }
    if(seeds) pfree(seeds);
    gop(q,"DistinctEndpointBFS");
    return true;
}

/* count(DISTINCT v) and WITH DISTINCT v RETURN count(v) share the
 * same set producer. Keep the actual aggregate (including NULL/empty
 * semantics) and remove only the redundant per-group membership test.
 * Never let a failed eligibility check change the fallback plan. */
static bool
ge_distinct_aggregate(GQuery *q,GOutput *out)
{
    GStage *s=out->stage;
    GColumn key={0};
    GStage projection={.nm=s->nm,.m=s->m,.distinct=true,.n=1,.nout=1,
                       .limit=-1,.cols=&key};
    GOutput source={.stage=&projection,.sink=out,.ctx=out->ctx};
    GExpr *agg;
    if(!pgadj_distinct_fusion || !s->aggregate || s->n!=1 ||
       s->cols[0].agg!=AG_COUNT) return false;
    agg=s->cols[0].expr;
    if(!agg->distinct || agg->star || agg->n!=1 || agg->a[0]->op!=X_VAR)
        return false;
    key.expr=agg->a[0];
    key.slot=key.expr->slot;
    out->unique_slot=key.slot+1;
    if(ge_endpoints(q,&source)){
        gop(q,"StreamDistinctAggregate");
        return true;
    }
    out->unique_slot=0;
    return false;
}
