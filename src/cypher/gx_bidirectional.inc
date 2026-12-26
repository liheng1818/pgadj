/* Two complete breadth layers meet on vertices, never on individual
 * arcs. Each shortest trail has exactly one vertex at the selected cut.
 * The right DAG points towards the original target. */
typedef struct GWave {
    HTAB *seen;
    GBNode *first;
    int n,depth;
} GWave;

static void
gb_suffix(GWalk *w,int pi,GBNode *left,GBNode *right,GUsed *trail,int len)
{
    GPath *p=w->match->p+pi;
    check_stack_depth();
    if(!right->depth){
        gemitpaths(w,pi,left,NULL,trail,len);
        return;
    }
    for(GPred *pred=right->pred;pred && !gstopped(w);pred=pred->next){
        int idx=len-right->depth;
        gcheck(w->q);
        trail[idx]=(GUsed){&pred->edge,pred->source->id,idx?trail+idx-1:NULL};
        gb_suffix(w,pi,left,pred->source,trail,len);
        if(!p->all) break;
    }
}

static void
gb_pair(GWalk *w,int pi,int64 start,int64 target)
{
    GQuery *q=w->q;
    GPath *p=w->match->p+pi;
    GRel *r=p->r;
    GWave side[2]={{0}};
    bool distance=p->length_only && !p->all && pi+1==w->match->n;
    MemoryContext ctx=AllocSetContextCreate(CurrentMemoryContext,"pgadj bidirectional",ALLOCSET_DEFAULT_SIZES);
    MemoryContext old=MemoryContextSwitchTo(ctx);
    HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(GBNode),.hcxt=ctx};
    q->info->searches++;q->info->pairs++;
    if(q->info->pairs==1) gop(q,"BidirectionalBFS");
    for(int i=0;i<2;i++){
        int64 id=i?target:start;
        GWave *s=side+i;
        s->seen=hash_create("pgadj wave",128,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
        s->first=hash_search(s->seen,&id,HASH_ENTER,NULL);
        *s->first=(GBNode){.id=id};s->n=1;
    }
    for(int len=1;len<=r->hi && side[0].n && side[1].n;len++){
        bool back=side[1].n<side[0].n ||
                  (side[1].n==side[0].n && side[0].depth>side[1].depth);
        GWave *a=side+back,*b=side+!back;
        int dir=back && r->dir!=2?1-r->dir:r->dir;
        GBNode *layer=a->first;
        bool hit=false;
        a->n=0;a->first=NULL;a->depth++;
        gxneed(len<=GX_DEPTH,"shortest path exceeds depth guard");
        for(GBNode *u=layer;u;u=u->next){
            gcheck(q);
            q->info->visited++;
            for(int k=0;k<r->n;k++){
                int n;
                GType *t=r->types[k];
                GEdge *edges=gx_expand(q->db,u->id,t->kind,dir,r->payload?t->att:0,&n);
                for(int i=0;i<n;i++){
                    int64 id=other_end(edges+i,u->id);
                    bool found;
                    GBNode *v;
                    if(p->nfilters && !g_shortest_accept(q,p,id)) continue;
                    v=hash_search(a->seen,&id,HASH_ENTER,&found);
                    if(!found){
                        GBNode *opp=hash_search(b->seen,&id,HASH_FIND,NULL);
                        *v=(GBNode){.id=id,.depth=a->depth,.next=a->first};
                        a->first=v;a->n++;
                        if(opp && opp->depth==b->depth) hit=true;
                    }
                    if(!distance && v->depth==a->depth && (!v->pred || p->all)){
                        GPred *pred=gxnew(GPred,1);
                        *pred=(GPred){u,edges[i],v->pred};
                        v->pred=pred;
                    }
                }
                pfree(edges);
            }
        }
        if(hit){
            MemoryContextSwitchTo(old);
            if(distance){
                q->info->distance_only++;q->info->paths++;
                q->env[p->slot]=(GV){.tag=GDIST,.i=len};
                gpattern(w,pi+1,NULL);
            }else{
                GUsed *trail=gxnew(GUsed,len);
                for(GBNode *v=a->first;v && !gstopped(w);v=v->next){
                    GBNode *opp=hash_search(b->seen,&v->id,HASH_FIND,NULL);
                    if(!opp || opp->depth!=b->depth) continue;
                    gb_suffix(w,pi,back?opp:v,back?v:opp,trail,len);
                    if(!p->all) break;
                }
                pfree(trail);
            }
            break;
        }
    }
    MemoryContextSwitchTo(old);
    MemoryContextDelete(ctx);
}
