/* Each nested pattern owns its own trail. Only EIDs in the current
 * MATCH are excluded. Parallel edges retain their multiplicity. */
typedef struct GUsed {
    GEdge *edge;
    int64 dst;
    struct GUsed *prev;
} GUsed;
typedef struct GWalk {
    GQuery *q;
    GOutput *out;
    GMatch *match;
    int mi;
    bool found,stop;
    struct GHistogram *hist;
    int64 source;
    GExpr *sub;
    GV result;
} GWalk;
static bool gstopped(GWalk *w){return w->stop || (w->out && w->out->done);}
static void gpattern(GWalk *,int,GUsed *);
static void gaccept(GQuery *,GOutput *);

#include "gx_correlate.inc"

static bool gfilter(GQuery *q,GExpr *e)
{
    MemoryContext old;
    bool ok;
    if(!e) return true;
    old=MemoryContextSwitchTo(q->tmp);
    ok=gx_true(geval(q,e));
    MemoryContextSwitchTo(old);
    if(old!=q->tmp) MemoryContextReset(q->tmp);
    return ok;
}

static bool gvertex_test(GQuery *q,GVertex *v,int64 id)
{
    GV key=gnode(id);
    bool ok=true;
    MemoryContext old;
    if(!v->fresh && gcmp(q->env[v->slot],key)) return false;
    if(v->label){
        GLabel *l=v->label;
        int label=gx_label(q->db,id);
        bool found=false;
        for(int j=0;j<l->n;j++) if(label==l->ids[j]) found=true;
        if(!found) return false;
        if(l->filteratt){
            bool null;
            Datum d;
            old=MemoryContextSwitchTo(q->tmp);
            d=gx_attr(q->db,id,l->filteratt,TEXTOID,&null);
            ok=!null && gxstr(TextDatumGetCString(d),l->filter);
            MemoryContextSwitchTo(old);
            if(old!=q->tmp) MemoryContextReset(q->tmp);
            if(!ok) return false;
        }
    }
    if(v->n){
        old=MemoryContextSwitchTo(q->tmp);
        for(int i=0;i<v->n && ok;i++){
            GV a=gprop(q,key,v->keys[i]),b=geval(q,v->vals[i]);
            ok=a.tag && b.tag && !gcmp(a,b);
        }
        MemoryContextSwitchTo(old);
        if(old!=q->tmp) MemoryContextReset(q->tmp);
        if(!ok) return false;
    }
    q->env[v->slot]=key;
    return true;
}

/* Only fresh variables whose constraints depend on this VID alone.
 * The exact key and per-binding scope prevent alias or collision reuse.
 * Do not share results between scans, commands or DML substeps. */
static bool
gvertex(GQuery *q,GVertex *v,int64 id)
{
    const Size bytes=2048*sizeof(int64);
    if(v->eligible && !hash_search(v->eligible,&id,HASH_FIND,NULL)){
        q->info->guard_rejects++;
        return false;
    }
    if(v->tested){
        int64 *slot=&v->tested[(uint64)id%2048];
        bool ok;
        if(*slot==id || *slot==-id){
            q->info->binding_hits++;
            if(*slot<0) return false;
            q->env[v->slot]=gnode(id);
            return true;
        }
        ok=gvertex_test(q,v,id);
        *slot=ok?id:-id;
        return ok;
    }
    if(pgadj_traversal_filters && !q->writing && v->fresh &&
       ((v->label && v->label->filteratt) || v->n) && v->attempts<32 &&
       ++v->attempts==32 && q->binding_bytes+bytes<=(Size)work_mem*64){
        for(int i=0;i<v->n;i++) if(v->vals[i]->op!=X_CONST) return gvertex_test(q,v,id);
        v->tested=MemoryContextAllocZero(q->root,bytes);
        q->binding_bytes+=bytes;
    }
    return gvertex_test(q,v,id);
}

static int64 other_end(GEdge *e,int64 id){return id==e->src?e->dst:e->src;}
static GV gpathval(int64 src,GUsed *u,GUsed *stop)
{
    int n=0;
    GV path=glist(GPATH,2),nodes,rels;
    for(GUsed *v=u;v!=stop;v=v->prev) n++;
    nodes=glist(GLIST,n+1);rels=glist(GLIST,n);
    nodes.l->n=n+1;rels.l->n=n;
    nodes.l->v[0]=gnode(src);
    while(u!=stop){
        nodes.l->v[n]=gnode(u->dst);
        rels.l->v[--n]=(GV){.tag=GREL,.e=u->edge};
        u=u->prev;
    }
    gappend(path.l,nodes);gappend(path.l,rels);
    return path;
}
static void gsegment(GWalk *w,int pi,int seg,int depth,int64 from,GUsed *used,GUsed *base)
{
    GQuery *q=w->q;
    GPath *p=&w->match->p[pi];
    GRel *r=&p->r[seg];
    check_stack_depth();
    gcheck(q);
    if(depth>=r->lo && gvertex(q,&p->v[seg+1],from)){
        if(seg+1<p->n) gsegment(w,pi,seg+1,0,from,used,base);
        else{
            if(p->slot>=0) q->env[p->slot]=gpathval(q->env[p->v[0].slot].i,used,base);
            gpattern(w,pi+1,used);
        }
    }
    if(gstopped(w) || depth>=r->hi) return;
    for(int j=0;j<r->n && !gstopped(w);j++){
        int n;
        GType *t=r->types[j];
        bool owned=false;
        GVertex *end=p->v+seg+1;
        bool into=!end->fresh && r->lo==1 && r->hi==1;
        bool stream=into || (w->out && w->out->stream) || (w->sub && w->sub->op==X_EXISTS);
        GArcCursor *cursor=NULL;
        GEdge edge,*edges=NULL;
        int att=r->payload?t->att:0;
        if(into && q->env[end->slot].tag!=GNODE) continue;
        if(stream)
            cursor=gx_cursor_open(q->db,from,t->kind,r->dir,att,into?q->env[end->slot].i:0);
        else edges=gb_read(q,from,t->kind,r->dir,att,&n,&owned);
        for(int i=0;!gstopped(w) && (stream?gx_cursor_next(cursor,&edge):i<n);i++){
            GEdge *e=stream?&edge:&edges[i];
            GUsed u={e,other_end(e,from),used};
            GUsed *prev;
            for(prev=used;prev && prev->edge->id!=e->id;prev=prev->prev);
            if(prev) continue;
            gxneed(depth<GX_DEPTH,"path exceeds execution depth guard");
            if(r->slot>=0) q->env[r->slot]=(GV){.tag=GREL,.e=e};
            if(r->edge_test && !gfilter(q,r->edge_test)){
                q->info->edge_rejects++;
                continue;
            }
            gsegment(w,pi,seg,depth+1,u.dst,&u,base);
        }
        if(cursor) gx_cursor_close(cursor);
        if(owned) pfree(edges);
    }
}
typedef struct GBNode GBNode;
typedef struct GPred {
    GBNode *source;
    GEdge edge;
    struct GPred *next;
} GPred;
struct GBNode {
    int64 id;
    int depth;
    GBNode *next;
    GPred *pred;
};
static void gemitpaths(GWalk *w,int pi,GBNode *cur,GUsed *base,GUsed *trail,int length)
{
    GQuery *q=w->q;
    GPath *p=&w->match->p[pi];
    check_stack_depth();
    gcheck(q);
    if(!cur->depth){
        if(p->slot>=0) q->env[p->slot]=gpathval(cur->id,length?trail+length-1:base,base);
        q->info->paths++;
        gpattern(w,pi+1,length?trail+length-1:base);
    }else{
        for(GPred *edge=cur->pred;edge && !gstopped(w);edge=edge->next){
            int j=cur->depth-1;
            trail[j]=(GUsed){&edge->edge,cur->id,j?&trail[j-1]:base};
            gemitpaths(w,pi,edge->source,base,trail,length);
            if(!p->all) break;
        }
    }
}
typedef struct GSearch {
    int64 origin;
    MemoryContext ctx;
    HTAB *seen;
    GBNode *head,*tail;
} GSearch;

/* Test a candidate before marking it visited or adding predecessors.
 * NULL cannot satisfy ALL in a WHERE clause. Restore the quantifier slot
 * even on rejection, since it is shared with final predicate evaluation. */
static inline bool
g_shortest_accept(GQuery *q,GPath *p,int64 id)
{
    for(int i=0;i<p->nfilters;i++){
        GExpr *e=p->node_filters[i];
        GV saved=q->env[e->slot],result;
        q->env[e->slot]=gnode(id);
        result=geval(q,e->a[1]);
        q->env[e->slot]=saved;
        if(!gx_true(result)) return false;
    }
    return true;
}

#include "gx_bidirectional.inc"

/* One lazy BFS per source and path descriptor. Finish the predecessor
 * layer before emitting an answer, even if the target was already seen. */
static void gshortest(GWalk *w,int pi,int64 start,int64 target,GUsed *base)
{
    GQuery *q=w->q;
    GPath *p=w->match->p+pi;
    GRel *r=p->r;
    GSearch *cache=p->cache;
    GBNode *hit;
    MemoryContext old;
    bool reuse=!base && w->out;
    gxneed(r->lo<=1,"shortest path lower bound must be zero or one");
    if(p->nfilters && (!g_shortest_accept(q,p,start) || !g_shortest_accept(q,p,target))) return;
    if(pgadj_bidirectional && reuse && start!=target && !w->out->multi &&
       (!p->v[0].fresh || p->v[0].seek[0]) && (!p->v[1].fresh || p->v[1].seek[0])){
        gb_pair(w,pi,start,target);
        return;
    }
    if(!reuse || !cache || cache->origin!=start){
        HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(GBNode)};
        MemoryContext bfs;
        if(reuse && cache) MemoryContextDelete(cache->ctx);
        bfs=AllocSetContextCreate(reuse?w->out->ctx:CurrentMemoryContext,
                                   "pgadj BFS predecessors",ALLOCSET_DEFAULT_SIZES);
        old=MemoryContextSwitchTo(bfs);
        ctl.hcxt=bfs;
        cache=gxnew(GSearch,1);
        cache->ctx=bfs; cache->origin=start;
        cache->seen=hash_create("pgadj visited",256,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
        cache->head=cache->tail=hash_search(cache->seen,&start,HASH_ENTER,NULL);
        *cache->head=(GBNode){.id=start};
        if(reuse) p->cache=cache;
        q->info->searches++;
    }else{
        old=MemoryContextSwitchTo(cache->ctx);
        q->info->resumes++;
    }
    hit=hash_search(cache->seen,&target,HASH_FIND,NULL);
    while(cache->head && cache->head->depth<r->hi && (!hit || cache->head->depth<hit->depth)){
        GBNode *u=cache->head;
        gcheck(q);
        q->info->visited++;
        for(int k=0;k<r->n;k++){
            int n;
            GEdge *edges=gx_expand(q->db,u->id,r->types[k]->kind,r->dir,r->payload?r->types[k]->att:0,&n);
            for(int i=0;i<n;i++){
                int64 id=other_end(edges+i,u->id);
                bool found;
                GBNode *v;
                GUsed *prior;
                for(prior=base;prior && prior->edge->id!=edges[i].id;prior=prior->prev);
                if(prior) continue;
                if(p->nfilters && !g_shortest_accept(q,p,id)) continue;
                v=hash_search(cache->seen,&id,HASH_ENTER,&found);
                if(!found){
                    gxneed(u->depth<GX_DEPTH,"shortest path exceeds depth guard");
                    *v=(GBNode){.id=id,.depth=u->depth+1};
                    cache->tail->next=v;cache->tail=v;
                    if(id==target) hit=v;
                }
                if(v->depth==u->depth+1 && (!v->pred || p->all)){
                    GPred *pred=gxnew(GPred,1);
                    *pred=(GPred){u,edges[i],v->pred};
                    v->pred=pred;
                }
            }
            pfree(edges);
        }
        cache->head=u->next;
    }
    MemoryContextSwitchTo(old);
    if(hit && hit->depth>=r->lo){
        GUsed *trail=gxnew(GUsed,hit->depth+1);
        gemitpaths(w,pi,hit,base,trail,hit->depth);
        pfree(trail);
    }
    if(!reuse) MemoryContextDelete(cache->ctx);
}
static int64 *gseeds(GQuery *q,GVertex *v,int probe,int *n)
{
    GV a;
    *n=0;
    if(!v->fresh){
        int64 *one;
        a=q->env[v->slot];
        if(!a.tag) return NULL;
        gxneed(a.tag==GNODE,"pattern expects a vertex");
        one=gxnew(int64,1);*one=a.i;*n=1;
        return one;
    }
    if(v->anchors){
        GExpr *x=v->anchors;
        int64 *ids=gxnew(int64,Max(1,x->n));
        for(int i=0;i<x->n;i++){
            GV value=geval(q,x->a[i]);
            int j;
            if(value.tag!=GNODE) continue;
            for(j=0;j<*n;j++) if(ids[j]==value.i) break;
            if(j==*n) ids[(*n)++]=value.i;
        }
        q->info->anchor_count+=*n;
        return ids;
    }
    if(!v->label) return gx_seeds(q->db,0,0,-1,n,0,NULL);
    if(v->seek[probe]){
        a=geval(q,v->seek[probe]);
        if(!a.tag) return NULL;
        gxneed(a.tag==GINT,"expected integer seed key");
        return gx_seeds(q->db,v->label->key,a.i,
                        v->label->n==1?v->label->ids[0]:0,n,0,NULL);
    }
    gxneed(v->label->n==1,"unkeyed composite label scan not supported");
    /* A label probe already has a visible heap slot. Test an exact
     * text literal there before routing each candidate through NODE. */
    if(pgadj_frontier_paths && v->text)
        return gx_seeds(q->db,0,0,v->label->ids[0],n,v->textatt,v->text);
    if(pgadj_frontier_paths && v->n==1 && v->vals[0]->op==X_CONST &&
       v->vals[0]->constant.tag==GSTR){
        GField *field=gfield(q,v->keys[0]);
        if(field && field->type==TEXTOID && !field->split)
            return gx_seeds(q->db,0,0,v->label->ids[0],n,field->att,v->vals[0]->constant.s);
    }
    return gx_seeds(q->db,0,0,v->label->ids[0],n,0,NULL);
}
static void gpattern(GWalk *w,int pi,GUsed *used)
{
    GQuery *q=w->q;
    GMatch *m=w->match;
    GPath *p;
    GVertex *v;
    int64 *first=NULL;
    int nfirst=0;
    check_stack_depth();
    if(pi>0 && m->p[pi-1].early && !gfilter(q,m->p[pi-1].early)){
        q->info->early++;
        return;
    }
    if(pi==m->n){
        if(w->hist){gc_record(w);return;}
        if(!gfilter(q,m->where)) return;
        w->found=true;
        if(w->sub){
            if(w->sub->op==X_EXISTS) w->stop=true;
            else gappend(w->result.l,gcopy(geval(q,w->sub->a[2])));
        }else gfeed(q,w->out,w->mi+1);
        return;
    }
    p=m->p+pi;v=p->v;
    if(!v->fresh && !v->label && !v->n && !p->shortest){
        GV from=q->env[v->slot];
        if(!from.tag) return;
        gxneed(from.tag==GNODE,"pattern expects a vertex");
        if(!p->n) gpattern(w,pi+1,used);
        else gsegment(w,pi,0,0,from.i,used,used);
        return;
    }
    for(int k=0;k<(!w->hist && v->fresh && v->seek[1]?2:1) && !gstopped(w);k++){
        int n;
        int64 *seeds=w->hist && !pi?gx_seeds(q->db,v->label->key,w->source,0,&n,0,NULL):gseeds(q,v,k,&n);
        if(!k){first=seeds;nfirst=n;}
        for(int i=0;i<n && !gstopped(w);i++){
            int64 id=seeds[i];
            gcheck(q);
            if(k){
                int j=0;
                while(j<nfirst && first[j]!=id) j++;
                if(j<nfirst) continue;
            }
            if(!gvertex(q,v,id)) continue;
            if(!p->n) gpattern(w,pi+1,used);
            else if(p->shortest){
                int count;
                int64 *ends=gseeds(q,v+1,0,&count);
                for(int j=0;j<count && !gstopped(w);j++)
                    if(gvertex(q,v+1,ends[j])) gshortest(w,pi,id,ends[j],used);
                if(ends) pfree(ends);
            }else gsegment(w,pi,0,0,id,used,used);
        }
        if(k && seeds) pfree(seeds);
    }
    if(first) pfree(first);
}
/* A bound one-edge existence test is a semi-join. A repeated endpoint
 * can build a snapshot-local set once in either direction. This is never
 * applied to row-producing paths, where parallel edges must survive. */
typedef struct GProbe {
    int64 last[2];
    GList *set;
    int side;
    bool bypass;
} GProbe;

static bool
gb_exists(GQuery *q,GExpr *x,GV *result)
{
    GMatch *m=x->sub;
    GPath *p=m->p;
    GRel *r=p->r;
    GProbe *b=x->probe;
    GV v[2];
    int side;
    if(m->n!=1 || m->where || p->n!=1 || p->slot>=0 || p->shortest ||
       r->lo!=1 || r->hi!=1 || r->n!=1 || r->slot>=0) return false;
    for(int i=0;i<2;i++){
        GVertex *a=p->v+i;
        if(a->fresh || a->label || a->n) return false;
        v[i]=q->env[a->slot];
        if(v[i].tag!=GNODE) return false;
    }
    if(!b) b=x->probe=MemoryContextAllocZero(q->batch,sizeof(*b));
    if(b->bypass) return false;
    if(!b->set){
        int n,dir=r->dir,kind=r->types[0]->kind;
        GEdge *edges;
        MemoryContext old;
        side=(b->last[1]==v[1].i)?1:(b->last[0]==v[0].i?0:-1);
        b->last[0]=v[0].i;b->last[1]=v[1].i;
        if(side<0) return false;
        if(side && dir!=2) dir=1-dir;
        if(gx_degree(q->db,v[side].i,kind,dir,4096)>=4096){
            b->bypass=true;return false;
        }
        edges=gx_expand(q->db,v[side].i,kind,dir,0,&n);
        old=MemoryContextSwitchTo(q->batch);
        b->side=side;b->set=glist(GLIST,n).l;
        for(int i=0;i<n;i++) gappend(b->set,gnode(other_end(edges+i,v[side].i)));
        MemoryContextSwitchTo(old);
        pfree(edges);
        q->info->semi_builds++;
    }
    if(b->last[b->side]!=v[b->side].i) return false;
    q->info->semi_hits++;
    *result=gbool(gcontains(b->set,v[1-b->side]));
    return true;
}
static GV gsubquery(GQuery *q,GExpr *x)
{
    GWalk w={.q=q,.match=x->sub,.sub=x};
    if(x->op==X_EXISTS && pgadj_trail_batch && work_mem>=512 && gb_exists(q,x,&w.result))
        return w.result;
    if(x->op==X_PATTERN && gc_lookup(&w)) return w.result;
    if(x->op==X_PATTERN) w.result=glist(GLIST,8);
    gpattern(&w,0,NULL);
    return x->op==X_EXISTS?gbool(w.found):w.result;
}
static void gfeed(GQuery *q,GOutput *o,int mi)
{
    GMatch *m;
    GWalk w={.q=q,.out=o,.mi=mi};
    check_stack_depth();
    if(mi==o->stage->nm){gaccept(q,o);return;}
    w.match=m=o->stage->m[mi];
    if(m->unwind){
        GV a=geval(q,m->unwind);
        if(!a.tag) return;
        gxneed(a.tag==GLIST,"UNWIND expects list");
        for(int i=0;i<a.l->n && !o->done;i++){
            q->env[m->lo]=a.l->v[i];
            gfeed(q,o,mi+1);
        }
    }else{
        gpattern(&w,0,NULL);
        if(m->optional && !w.found){
            memset(q->env+m->lo,0,(m->hi-m->lo)*sizeof(GV));
            gfeed(q,o,mi+1);
        }
    }
}
