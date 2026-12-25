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
    if(!key || key->op!=X_VAR || key->slot!=dst->slot ||
       !test || test->op!=X_OP || !gxstr(test->name,"<>") || test->n!=2 ||
       test->a[0]->op!=X_VAR || test->a[1]->op!=X_VAR ||
       !((test->a[0]->slot==src->slot && test->a[1]->slot==dst->slot) ||
         (test->a[1]->slot==src->slot && test->a[0]->slot==dst->slot))) return false;
    /* Source expressions must be deterministic even on a budget fallback. */
    for(int j=0;j<src->n;j++) if(src->vals[j]->op!=X_CONST) return false;
    seeds=gseeds(q,src,0,&count);
    for(int i=0;i<count;i++){
        int n=0;
        uint64 *queue;
        if(!gvertex(q,src,seeds[i])) continue;
        queue=gx_endpoints(q->db,seeds[i],r->types[0]->kind,r->dir,r->hi,&n);
        if(!queue){
            pfree(seeds);
            return false;
        }
        /* Deduplicate across matching sources, never exclude a vertex
         * merely because it was also a seed in a different expansion. */
        for(int j=1;j<n;j++){
            gcheck(q);
            if(gvertex(q,dst,queue[j])) gaccept(q,out);
        }
        pfree(queue);
    }
    if(seeds) pfree(seeds);
    gop(q,"DistinctEndpointBFS");
    return true;
}
