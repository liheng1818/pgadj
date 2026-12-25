/* Only the existence of an endpoint matters when the sole consumer of a
 * collected source key is IN. For a zero-lower-bound unbounded trail, any
 * witness can be shortened to a simple path by removing cycles. Never reuse
 * partial negatives from the active recursion stack. */
enum {GR_END=1,GR_TEST=2,GR_INCOMPLETE=4};
typedef struct GReachKey {
    int64 vid;
    bool busy,done;
    int flags;
} GReachKey;
typedef struct GReach {
    GQuery *q;
    GPath *p;
    GExpr *test;
    HTAB *map;
    int limit;
} GReach;
static int
gr_suffix(GReach *state,int64 vid,int depth)
{
    GQuery *q=state->q;
    GPath *p=state->p;
    GRel *r=p->r;
    GReachKey *key;
    int flags=0;
    bool found;
    check_stack_depth();
    gcheck(q);
    key=hash_search(state->map,&vid,HASH_ENTER,&found);
    if(found && key->done){q->info->reach_reuse++;return key->flags;}
    if(found && key->busy){q->info->reach_cycles++;return GR_INCOMPLETE;}
    gxneed(depth<=GX_DEPTH,"reachability exceeds depth guard");
    key->busy=true;key->done=false;
    q->info->reach_visits++;
    if(gvertex(q,p->v+1,vid)){
        flags=GR_END;
        if(gfilter(q,state->test)) flags|=GR_TEST;
    }
    for(int k=0;k<r->n && !(flags&GR_TEST);k++){
        int n;
        bool own;
        GEdge *edges=gb_read(q,vid,r->types[k]->kind,r->dir,0,&n,&own);
        for(int i=0;i<n && !(flags&GR_TEST);i++)
            flags|=gr_suffix(state,other_end(edges+i,vid),depth+1);
        if(own) pfree(edges);
    }
    key->busy=false;
    if((flags&GR_TEST) || !(flags&GR_INCOMPLETE)){
        key->done=true;
        key->flags=flags&(GR_END|GR_TEST);
        flags=key->flags;
    }
    if(!key->done || hash_get_num_entries(state->map)>state->limit)
        hash_search(state->map,&vid,HASH_REMOVE,NULL);
    return flags;
}
/* Restrict decomposition to vertex-local equalities. The first flag is
 * needed because a true source predicate alone never supplies a witness. */
static bool
gr_local(GExpr *e,int slot)
{
    if(!e || e->op!=X_OP || !gxstr(e->name,"=")) return false;
    for(int k=0;k<2;k++){
        GExpr *x=e->a[k];
        if(x->op==X_PROP && x->a[0]->op==X_VAR && x->a[0]->slot==slot &&
           e->a[1-k]->op==X_CONST) return true;
    }
    return false;
}
#include "gx_reverse_set.inc"
static bool
gr_execute(GQuery *q,GOutput *o)
{
    GStage *s=o->stage;
    GMatch *m;
    GPath *p;
    GExpr *filter,*left=NULL,*arg=s->cols->expr->a[0];
    GReach state={.q=q};
    HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(GReachKey),.hcxt=q->batch};
    int n;
    int64 *ids;
    if(!pgadj_reach_sets || work_mem<512 || s->nm!=1 || s->nsort || s->where ||
       s->limit>=0 || s->skip || s->distinct) return false;
    m=s->m[0];
    if(m->optional || m->n!=1 || m->unwind) return false;
    p=m->p;filter=m->where;
    if(p->n!=1 || p->shortest || p->slot>=0 || !p->v->fresh || !p->v[1].fresh ||
       !p->v->label || p->v[0].n || p->v[1].n || p->v->seek[0] || p->v->anchors ||
       p->r->lo!=0 || p->r->hi!=INT_MAX || p->r->slot>=0 || p->r->predicate ||
       arg->op!=X_PROP || arg->a[0]->op!=X_VAR || arg->a[0]->slot!=p->v->slot) return false;
    if(filter && (filter->op==X_OR || filter->op==X_AND) && filter->n==2){
        int k=gr_local(filter->a[0],p->v->slot)?0:1;
        left=filter->a[k];state.test=filter->a[1-k];
        if(!gr_local(left,p->v->slot)) return false;
    }else state.test=filter;
    if(state.test && !gr_local(state.test,p->v[1].slot)) return false;
    state.p=p;state.limit=Min((int64)131072,(int64)work_mem*2);
    state.map=hash_create("pgadj membership suffixes",512,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    gop(q,"ReachableMembership");
    if(gi_invert(&state,o,left)) return true;
    ids=gseeds(q,p->v,0,&n);
    for(int i=0;i<n;i++){
        int mask=GR_TEST;
        if(!gvertex(q,p->v,ids[i])) continue;
        if(left){
            bool pass=gfilter(q,left);
            if(filter->op==X_AND && !pass) continue;
            if(filter->op==X_OR && pass) mask=GR_END;
        }
        if(gr_suffix(&state,ids[i],0)&mask) gaccept(q,o);
    }
    if(ids) pfree(ids);
    return true;
}
