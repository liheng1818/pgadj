/* For a constant-valued pattern comprehension with keyed endpoints,
 * factor out the terminal equality. Materialize one histogram per source
 * key for the statement snapshot. Counts are trail counts, not degrees.
 * Equal OR pairs must contribute only once, even for a self loop. */
typedef struct GPairKey {int64 from,to,marker;} GPairKey;
typedef struct GPairCount {GPairKey key;int count;} GPairCount;
typedef struct GHistogram {
    HTAB *counts;
    GExpr *source[2],*target[2];
    int arms,slot,att;
    bool disabled;
} GHistogram;

static bool
gc_endpoints(GQuery *q,GExpr *x,GHistogram *h)
{
    GMatch *m=x->sub;
    GVertex *a,*b;
    GExpr *test=m->where;
    if(!m->n || !test || m->optional || !x->a[2] || x->a[2]->op!=X_CONST) return false;
    a=m->p[0].v;
    if(!a->label || !a->fresh || !a->seek[0] || a->anchors || !a->label->key) return false;
    b=a;
    for(int i=0;i<m->n;i++){
        GPath *p=m->p+i;
        if(p->n!=1 || p->slot>=0 || p->shortest || p->r->predicate ||
           p->r->lo!=1 || p->r->hi!=1 || p->v->slot!=b->slot ||
           p->v->n || p->v[1].n || !p->v[1].fresh || p->v[1].anchors) return false;
        b=p->v+1;
    }
    if(!b->label || !b->label->key) return false;
    h->slot=b->slot;h->att=b->label->key;
    h->arms=test->op==X_OR?test->n:1;
    if(h->arms<1 || h->arms>2) return false;
    for(int i=0;i<h->arms;i++){
        GExpr *term=test->op==X_OR?test->a[i]:test;
        if(term->op!=X_AND || term->n!=2) return false;
        h->source[i]=gprobe(q,a,term,m->lo);
        h->target[i]=gprobe(q,b,term,m->lo);
        /* gprobe also descends into conjunctions. Do not lose residuals. */
        if(term->a[0]->op!=X_OP || term->a[1]->op!=X_OP ||
           !h->source[i] || !h->target[i] || a->seek[i]!=h->source[i]) return false;
    }
    return true;
}

static void
gc_record(GWalk *w)
{
    GQuery *q=w->q;
    GHistogram *h=w->hist;
    bool null,found;
    Datum raw=gx_attr(q->db,q->env[h->slot].i,h->att,INT8OID,&null);
    GPairKey key;
    GPairCount *entry;
    if(null) return;
    key=(GPairKey){w->source,DatumGetInt64(raw),0};
    entry=hash_search(h->counts,&key,HASH_ENTER,&found);
    if(!found){
        entry->count=0;
        if(++q->paired_keys>(uint64)work_mem*128/96){
            h->disabled=true;w->stop=true;q->info->correlation_fallbacks++;
            return;
        }
    }
    gxneed(entry->count<INT_MAX,"pattern result too large");
    entry->count++;
}

static bool
gc_lookup(GWalk *w)
{
    GQuery *q=w->q;
    GExpr *x=w->sub;
    GHistogram *h=x->hist;
    GPairKey pairs[2];
    int64 total=0;
    if(!pgadj_correlate || work_mem<512 || q->paired_keys>(uint64)work_mem*128/96) return false;
    if(!h){
        HASHCTL ctl={.keysize=sizeof(GPairKey),.entrysize=sizeof(GPairCount),.hcxt=q->batch};
        h=x->hist=MemoryContextAllocZero(q->batch,sizeof(*h));
        if(!gc_endpoints(q,x,h)){h->disabled=true;return false;}
        h->counts=hash_create("pgadj endpoint counts",64,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
        gop(q,"CorrelatedTrailCounts");
    }
    if(h->disabled) return false;
    for(int i=0;i<h->arms;i++){
        GV a=geval(q,h->source[i]),b=geval(q,h->target[i]);
        if(a.tag!=GINT || b.tag!=GINT) return false;
        pairs[i]=(GPairKey){a.i,b.i,0};
    }
    for(int i=0;i<h->arms;i++){
        GPairKey k=pairs[i],marker={k.from,0,1};
        GPairCount *entry;
        if(i && pairs[0].from==k.from && pairs[0].to==k.to) continue;
        if(!hash_search(h->counts,&marker,HASH_FIND,NULL)){
            GWalk scan={.q=q,.match=w->match,.hist=h,.source=k.from};
            gpattern(&scan,0,NULL);
            if(h->disabled) return false;
            hash_search(h->counts,&marker,HASH_ENTER,NULL);
            q->paired_keys++;q->info->correlation_builds++;
        }else q->info->correlation_hits++;
        entry=hash_search(h->counts,&k,HASH_FIND,NULL);
        if(entry) total+=entry->count;
    }
    gxneed(total<MaxAllocSize/sizeof(GV),"pattern result too large");
    w->result=glist(GLIST,Max(1,total));
    for(int i=0;i<total;i++) gappend(w->result.l,x->a[2]->constant);
    return true;
}
