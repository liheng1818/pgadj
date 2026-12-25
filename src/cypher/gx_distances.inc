/* Distance-only shortestPath over a bound input bag. Store just the
 * requested VIDs and their first layer. Replay the original bag, so
 * duplicates, group order and aliases behave like the ordinary walker. */
typedef struct GTarget {
    int64 vid;
    int distance;
} GTarget;
typedef struct GTargets {
    HTAB *by_id;
    int reached,required;
    int cutoff;
} GTargets;

static bool
gi_layer(void *arg,const uint64 *ids,int n,int depth)
{
    GTargets *t=arg;
    for(int i=0;i<n;i++){
        GTarget *v=hash_search(t->by_id,ids+i,HASH_FIND,NULL);
        if(v && v->distance<0){
            v->distance=depth;
            if(++t->reached==t->required) t->cutoff=depth;
        }
    }
    return t->cutoff!=0;
}

/* Only one group per destination, ordered first by ascending distance.
 * A strict layer boundary retains all ties for secondary keys and SKIP. */
static bool
gi_ranked(GStage *s,GPath *p)
{
    int group=-1,minimum=-1;
    if(s->n!=2 || s->nout!=2 || s->limit<=0 || !s->nsort || s->dir[0]!=1 ||
       s->where || s->distinct || s->sort[0]->op!=X_VAR) return false;
    for(int i=0;i<2;i++){
        GColumn *c=s->cols+i;
        GExpr *e=c->expr;
        if(!c->agg && e->op==X_VAR && e->slot==p->v[1].slot) group=i;
        if(c->agg==AG_MIN && c->slot==s->sort[0]->slot && e->n==1){
            GExpr *x=e->a[0];
            if(x->op==X_CALL && gxstr(x->name,"length") && x->n==1 &&
               x->a[0]->op==X_VAR && x->a[0]->slot==p->slot) minimum=i;
        }
    }
    for(int i=1;i<s->nsort;i++){
        GExpr *e=s->sort[i];
        if(e->op==X_CALL && gxstr(e->name,"tointeger") && e->n==1) e=e->a[0];
        if(e->op==X_PROP) e=e->a[0];
        if(e->op!=X_VAR) return false;
    }
    return group>=0 && minimum>=0;
}

static bool
gi_distances(GQuery *q,GOutput *o,GOutput *in)
{
    GStage *s=o->stage;
    GMatch *m;
    GPath *p;
    GRel *r;
    GTargets t={0};
    HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(GTarget),.hcxt=q->batch};
    int a=-1,b=-1;
    int64 origin=0;
    if(q->writing || o->stream || in->n<8 || (uint64)in->n*64>(uint64)work_mem*128 ||
       s->nm!=1 || !(m=s->m[0]) || m->n!=1 || m->optional || m->where || m->unwind)
        return false;
    p=m->p;r=p->r;
    if(!p->shortest || p->all || p->n!=1 || !p->length_only || p->slot<0 ||
       p->early || r->n!=1 || r->lo>1 || r->hi<1 || r->hi>GX_DEPTH ||
       r->slot>=0 || r->predicate || p->v->fresh || p->v[1].fresh ||
       p->v->label || p->v[1].label || p->v->n || p->v[1].n) return false;
    for(int i=0;i<in->stage->n;i++){
        if(in->stage->cols[i].slot==p->v->slot) a=i;
        if(in->stage->cols[i].slot==p->v[1].slot) b=i;
    }
    if(a<0 || b<0) return false;
    for(int i=0;i<in->n;i++){
        GV *v=in->rows[i]->v;
        if(v[a].tag!=GNODE || v[b].tag!=GNODE || (i && v[a].i!=origin) ||
           v[a].i==v[b].i) return false;
        origin=v[a].i;
    }
    t.by_id=hash_create("pgadj distance targets",in->n,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    for(int i=0;i<in->n;i++){
        GTarget *v=hash_search(t.by_id,&in->rows[i]->v[b].i,HASH_ENTER,NULL);
        v->distance=-1;
    }
    t.required=hash_get_num_entries(t.by_id);
    if(gi_ranked(s,p)) t.required=Min(s->limit,t.required);
    if(gx_endpoints(q->db,origin,r->types[0]->kind,r->dir,r->hi,gi_layer,&t)<0)
        return false;
    gop(q,"DistanceSetBFS");
    q->info->searches++;
    q->info->wave_hits+=t.reached;
    if(t.cutoff && t.cutoff<r->hi) q->info->wave_stops++;
    for(int i=0;i<in->n;i++){
        GV *row=in->rows[i]->v;
        GTarget *v=hash_search(t.by_id,&row[b].i,HASH_FIND,NULL);
        if(v->distance<0) continue;
        gassign(q,in->stage,row);
        q->env[p->slot]=(GV){.tag=GDIST,.i=v->distance};
        q->info->paths++;q->info->distance_only++;
        gaccept(q,o);
    }
    return true;
}
