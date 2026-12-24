/* Runtime planning at a WITH barrier. Input rows are now known, including
 * actual list size and repeated bindings. A single scalar payload per source
 * set is required. Otherwise retain the ordinary nested expansion. */
#include "access/stratnum.h"

typedef struct GMember { int64 id; int mult; } GMember;
typedef struct GFront {
    GQuery *q;
    GWalk walk;
    HTAB *members;
    int source,n;
    int64 estimate;
} GFront;

static bool
gf_step(GPath *p)
{
    return p->n==1 && !p->shortest && p->slot<0 && p->r->lo==1 && p->r->hi==1;
}

static GMember *
gf_lookup(GFront *f,int64 id)
{
    GMember *entry=hash_search(f->members,&id,HASH_FIND,NULL);
    f->q->info->probes++;
    if(entry) f->q->info->hash_hits++;
    return entry;
}

static bool
gf_load(GFront *f,GOutput *input)
{
    GQuery *q=f->q;
    GStage *prev=input->stage;
    GMatch *m=f->walk.match;
    int pos=-1,n=input->n;
    GList *list=NULL;
    int64 total=0;
    int sampled=0;
    HASHCTL h={.keysize=sizeof(int64),.entrysize=sizeof(GMember),.hcxt=CurrentMemoryContext};
    if(!n) return false;
    gassign(q,prev,input->rows[0]->v);
    if(f->walk.mi){
        GMatch *u=f->walk.out->stage->m[0];
        GV v;
        if(n!=1 || u->lo!=f->source || !u->unwind || u->unwind->op!=X_VAR) return false;
        v=q->env[u->unwind->slot];
        if(v.tag!=GLIST) return false;
        list=v.l;n=list->n;
    }else{
        for(int j=0;j<prev->n;j++) if(prev->cols[j].slot==f->source) pos=j;
        if(pos<0) return false;
    }
    if(n<8 || (uint64)n*64>(uint64)work_mem*1024) return false;
    f->members=hash_create("pgadj bound source bag",n,&h,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    for(int i=0;i<n;i++){
        GV a=list?list->v[i]:input->rows[i]->v[pos];
        bool found;
        GMember *entry;
        gcheck(q);
        if(a.tag!=GNODE) return false;
        if(!list){
            for(int j=0;j<prev->n;j++){
                GV first=input->rows[0]->v[j],other=input->rows[i]->v[j];
                if(j!=pos && (first.tag>GNODE || first.tag!=other.tag || gcmp(first,other))) return false;
            }
        }
        entry=hash_search(f->members,&a.i,HASH_ENTER,&found);
        if(!found) entry->mult=0;
        entry->mult++;
        /* A bounded, regularly spaced sample uses the same snapshot and
         * adjacency reader. Include this planning work in execution counters. */
        if(i%(1+(n-1)/8)==0){
            GRel *rel=m->p->r;
            for(int t=0;t<rel->n;t++){
                int count;
                GEdge *e=gx_expand(q->db,a.i,rel->types[t]->kind,rel->dir,0,&count);
                total+=count;
                pfree(e);
            }
            sampled++;
        }
    }
    f->n=n;
    f->estimate=(total*n)/sampled;
    q->info->frontier+=n;
    q->info->adjacency_samples+=sampled;
    q->info->estimate+=f->estimate;
    return true;
}

/* The property side is already bound. Bind each occurrence in the input
 * bag and continue through the original predicate and projection code. */
static void
gf_emit(GFront *f,GMember *member,GEdge *edge,GUsed *rest,int next)
{
    GQuery *q=f->q;
    GRel *rel=f->walk.match->p->r;
    GUsed trail={edge,other_end(edge,member->id),rest};
    q->env[f->source]=gnode(member->id);
    if(rel->slot>=0) q->env[rel->slot]=(GV){.tag=GREL,.e=edge};
    for(int j=0;j<member->mult;j++) gpattern(&f->walk,next,&trail);
}

static int
gf_bound(GExpr *x,int slot,const char *name,int64 *value)
{
    if(!x || x->op!=X_OP) return 0;
    for(int i=0;i<2;i++){
        GExpr *a=x->a[i],*v=x->a[1-i];
        int op;
        if(a->op!=X_PROP || a->a[0]->op!=X_VAR || a->a[0]->slot!=slot ||
           !gxstr(a->name,name) || v->op!=X_CONST || v->constant.tag!=GINT) continue;
        op=gxstr(x->name,"<")?BTLessStrategyNumber:
           gxstr(x->name,"<=")?BTLessEqualStrategyNumber:
           gxstr(x->name,">")?BTGreaterStrategyNumber:
           gxstr(x->name,">=")?BTGreaterEqualStrategyNumber:0;
        *value=v->constant.i;
        if(op) return i?6-op:op;
    }
    return 0;
}

static bool
gf_ordered(GFront *f)
{
    GQuery *q=f->q;
    GOutput *o=f->walk.out;
    GStage *s=o->stage;
    GMatch *m=f->walk.match;
    GVertex *v=m->p->v+1;
    GRel *r=m->p->r;
    GExpr *key=s->leading;
    GField *field;
    GRange *scan;
    int64 cutoff=0,id,stamp;
    int strategy,seen=0,budget;
    bool done=true;
    if(m->n!=1 || !key || key->op!=X_PROP || key->a[0]->op!=X_VAR || key->a[0]->slot!=v->slot ||
       !v->label || s->limit>4096 || f->estimate<s->limit) return false;
    field=gfield(q,key->name);
    strategy=gf_bound(m->where,v->slot,key->name,&cutoff);
    if(!strategy || !field || field->type!=INT8OID) return false;
    scan=gx_range_open(q->db,false,field->att,strategy,cutoff,v->label->ids,v->label->n,s->dir[0]<0);
    if(!scan) return false;
    budget=Min((int64)16384,Max((int64)128,f->estimate/4));
    while(gx_range_next(scan,&id,&stamp,NULL)){
        gcheck(q);
        /* Never cut through a tie. Secondary keys belong to the Cypher
         * comparator and need not coincide with the physical index order. */
        if(o->n==s->limit && gcmp(gint(stamp),o->rows[o->worst]->order[0])*s->dir[0]>0){
            q->info->range_stops++;
            break;
        }
        if(++seen>budget){done=false;break;}
        if(!id || !gvertex(q,v,id)) continue;
        for(int j=0;j<r->n;j++){
            int n;
            GType *t=r->types[j];
            GEdge *edges=gx_expand(q->db,id,t->kind,r->dir==2?2:1-r->dir,r->slot>=0?t->att:0,&n);
            for(int i=0;i<n;i++){
                GMember *mem=gf_lookup(f,other_end(edges+i,id));
                if(!mem) continue;
                q->info->range_hits++;
                gf_emit(f,mem,edges+i,NULL,1);
            }
            pfree(edges);
        }
    }
    gx_range_close(scan);
    if(!done){
        /* A bounded prefix cannot prove completeness. Discard it in full
         * before resuming the original plan. No aggregate state exists here. */
        for(int i=0;i<o->n;i++) MemoryContextDelete(o->rows[i]->arena);
        o->n=o->worst=0;o->seq=0;
        q->info->restarts++;
        gop(q,"OrderedBudgetFallback");
        return false;
    }
    gop(q,"OrderedPropertyExpand");
    return true;
}

/* Pivot (set)-[a]-(mid), (mid)-[b]-(end) at a key or an invariant
 * IN-list. EIDs must remain unique across all arms of the same MATCH. */
static bool
gf_stable(GFront *f,GExpr *x)
{
    if(x->op==X_CONST) return true;
    if(x->op==X_VAR) return x->slot<f->walk.match->lo && x->slot!=f->source;
    return false;
}

static GExpr *
gf_in(GFront *f,GExpr *x,int slot)
{
    if(!x) return NULL;
    if(x->op==X_AND){
        for(int i=0;i<x->n;i++){
            GExpr *v=gf_in(f,x->a[i],slot);
            if(v) return v;
        }
    }
    if(x->op==X_OP && gxstr(x->name,"IN") && x->a[0]->op==X_VAR &&
       x->a[0]->slot==slot && x->a[1]->op==X_LIST){
        GExpr *list=x->a[1];
        if(list->n>GX_MAX) return NULL;
        for(int i=0;i<list->n;i++) if(!gf_stable(f,list->a[i])) return NULL;
        return list;
    }
    return NULL;
}

static bool
gf_mid_expr(GExpr *x,int mid)
{
    if(!x) return false;
    if(x->op==X_CONST) return true;
    if(x->op==X_VAR) return x->slot==mid;
    if(x->op!=X_AND && x->op!=X_OP && x->op!=X_PROP) return false;
    for(int i=0;i<x->n;i++) if(!gf_mid_expr(x->a[i],mid)) return false;
    return true;
}

typedef struct GArm { int64 id; GEdge *e; int n; } GArm;
static bool
gf_pivot(GFront *f)
{
    GQuery *q=f->q;
    GMatch *m=f->walk.match;
    GPath *p=m->p,*b;
    GVertex *mid=p->v+1,*end;
    GRel *first=p->r,*second;
    int64 *ids=NULL,total=0;
    int count=0,narms=0;
    GArm *arms;
    bool early=gf_mid_expr(p->early,mid->slot);
    bool keyed;
    if(m->n<2 || !gf_step(m->p+1)) return false;
    b=m->p+1;end=b->v+1;second=b->r;
    if(b->v->slot!=mid->slot || b->v->fresh || b->v->label || b->v->n || !end->fresh) return false;
    keyed=end->n==1 && end->seek[0] && gf_stable(f,end->seek[0]);
    if(keyed){
        ids=gseeds(q,end,0,&count);
        if(count>GX_MAX) return false;
    }else{
        GExpr *x=gf_in(f,m->where,end->slot);
        if(!x || end->n) return false;
        ids=gxnew(int64,GX_MAX);
        for(int i=0;i<x->n;i++){
            GV v=geval(q,x->a[i]);
            int j;
            if(!v.tag) continue;
            if(v.tag!=GNODE) return false;
            for(j=0;j<count;j++) if(ids[j]==v.i) break;
            if(j==count) ids[count++]=v.i;
        }
    }
    /* Materialize only the small arm before committing. If observed work
     * exceeds the forward estimate no input has yet reached the aggregate. */
    arms=gxnew(GArm,Max(1,count*second->n));
    for(int j=0;j<count;j++){
        if(!gvertex(q,end,ids[j])) continue;
        q->info->anchor_count++;
        for(int k=0;k<second->n;k++){
            GType *t=second->types[k];
            GArm *a=arms+narms++;
            a->id=ids[j];
            a->e=gx_expand(q->db,a->id,t->kind,second->dir==2?2:1-second->dir,
                           second->slot>=0?t->att:0,&a->n);
            total+=a->n;
            q->info->reverse_rows+=a->n;
            if(total>Max((int64)32,f->estimate/2) ||
               total*sizeof(GEdge)>(uint64)work_mem*512){
                q->info->restarts++;
                gop(q,"ReverseBudgetFallback");
                return false;
            }
        }
    }
    gop(q,keyed?"ReverseKeyExpand":"ReverseSetExpand");
    for(int j=0;j<narms;j++){
        GArm *a=arms+j;
        q->env[end->slot]=gnode(a->id);
        for(int k=0;k<a->n;k++){
            GEdge *outer=a->e+k;
            int64 id=other_end(outer,a->id);
            GUsed used={outer,a->id,NULL};
            gcheck(q);
            if(!gvertex(q,mid,id)) continue;
            if(early && !gfilter(q,p->early)){q->info->early++;continue;}
            if(second->slot>=0) q->env[second->slot]=(GV){.tag=GREL,.e=outer};
            for(int t=0;t<first->n;t++){
                GType *type=first->types[t];
                int n;
                GEdge *edges=gx_expand(q->db,id,type->kind,first->dir==2?2:1-first->dir,
                                       first->slot>=0?type->att:0,&n);
                for(int u=0;u<n;u++){
                    GMember *entry;
                    if(edges[u].id==outer->id) continue;
                    entry=gf_lookup(f,other_end(edges+u,id));
                    if(entry) gf_emit(f,entry,edges+u,&used,2);
                }
                pfree(edges);
            }
        }
    }
    return true;
}


/* A bounded property scan on a single directed edge type can be cheaper
 * than visiting every incident edge of a large frontier. Buffer qualifying
 * edges only. Do not update any group until EOF proves completeness. */
static bool
gf_relationship(GFront *f)
{
    GQuery *q=f->q;
    GMatch *m=f->walk.match;
    GRel *r=m->p->r;
    GType *type;
    GEdge *matches,edge;
    int strategy,seen=0,n=0,cap=32,budget;
    int64 cutoff=0,id,stamp;
    GRange *scan;
    bool done=true;
    if(m->n!=1 || r->n!=1 || r->slot<0 || r->dir==2 ||
       !f->walk.out->stage->aggregate || !f->estimate) return false;
    type=r->types[0];
    if(!type->att) return false;
    strategy=gf_bound(m->where,r->slot,type->field,&cutoff);
    if(!strategy) return false;
    scan=gx_range_open(q->db,true,type->att,strategy,cutoff,&type->kind,1,false);
    if(!scan) return false;
    budget=Min((int64)524288,Max((int64)128,f->estimate*3/4));
    matches=gxnew(GEdge,cap);
    while(gx_range_next(scan,&id,&stamp,&edge)){
        gcheck(q);
        if(++seen>budget){done=false;break;}
        if(!id || !gf_lookup(f,r->dir?edge.dst:edge.src)) continue;
        if(n==cap){
            if((uint64)cap*2*sizeof(GEdge)>(uint64)work_mem*512){done=false;break;}
            cap*=2;
            matches=repalloc(matches,sizeof(GEdge)*cap);
        }
        matches[n++]=edge;
    }
    gx_range_close(scan);
    if(!done){
        pfree(matches);
        q->info->restarts++;
        gop(q,"EdgeBudgetFallback");
        return false;
    }
    q->info->range_hits+=n;
    gop(q,"EdgePropertyFilter");
    for(int i=0;i<n;i++){
        GEdge *e=matches+i;
        int64 src=r->dir?e->dst:e->src;
        GMember *entry=hash_search(f->members,&src,HASH_FIND,NULL);
        if(gvertex(q,m->p->v+1,other_end(e,src))) gf_emit(f,entry,e,NULL,1);
    }
    pfree(matches);
    return true;
}


static bool
gf_run(GQuery *q,GOutput *o,GOutput *input)
{
    GStage *s=o->stage;
    GFront f={.q=q};
    GMatch *m;
    GVertex *src;
    int mi=s->nm-1;
    if(!pgadj_frontier_paths || !input || mi<0 || mi>1 || (mi && !s->m[0]->unwind)) return false;
    m=s->m[mi];
    if(m->unwind || m->optional || !gf_step(m->p)) return false;
    if(m->n==1 && (!s->leading || s->leading->op!=X_PROP) &&
       !(s->aggregate && m->p->r->slot>=0)) return false;
    src=m->p->v;
    if(src->fresh || src->n || src->label || !src[1].fresh || src[1].n) return false;
    f.source=src->slot;
    f.walk=(GWalk){.q=q,.out=o,.mi=mi,.match=m};
    if(!gf_load(&f,input)) return false;
    if(gf_ordered(&f) || gf_pivot(&f) || gf_relationship(&f)) return true;
    return false;
}
