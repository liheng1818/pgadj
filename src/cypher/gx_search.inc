/* Connected fixed MATCH arms only. DP keeps a cheapest left-deep order
 * per subset. Inputs and bound variables are local to the current scope.
 * A keyed endpoint can shrink the next frontier but its predicate is
 * always checked. Reverse traversal never changes the edge's stored ends. */
typedef struct GPState {
    double cost,rows;
    int choice;
} GPState;
static bool
gp_known(GMatch *m,int mask,int slot)
{
    if(slot<m->lo) return true;
    for(int j=0;j<m->n;j++) if(mask&(1<<j))
        if(m->p[j].v[0].slot==slot || m->p[j].v[1].slot==slot) return true;
    return false;
}
static void
gp_apply(GQuery *q,GMatch *m,GPOrder *plan)
{
    GPath *order=gxnew(GPath,m->n);
    int mask=0;
    bool changed=false;
    for(int i=0;i<m->n;i++){
        int arm=plan->seq[i]/2,rev=plan->seq[i]%2;
        GPath *p=order+i;
        *p=m->p[arm];
        p->v=gxnew(GVertex,2);
        for(int j=0;j<2;j++){
            GVertex *v=p->v+j;
            *v=m->p[arm].v[j^rev];
            v->fresh=!gp_known(m,mask,v->slot) && (!j || v->slot!=p->v->slot);
        }
        if(rev){
            p->r=gxnew(GRel,1);*p->r=*m->p[arm].r;
            if(p->r->dir!=2) p->r->dir=1-p->r->dir;
        }
        changed|=arm!=i || rev;
        mask|=1<<arm;
    }
    m->p=order;
    if(changed){q->info->reorders++;gop(q,"ReorderExpand");}
}
static void
gp_order(GQuery *q,GMatch *m)
{
    GPOrder key={0},*cached=NULL;
    GPState *dp;
    int end;
    if(!pgadj_pattern_search || m->optional || m->unwind || m->n<2) return;
    if(m->n>GP_ARMS){q->info->budget_skips++;return;}
    key.n=m->n;key.epoch=gp_epoch;key.graph=q->graph;
    /* Bound frontier consumers already have a separate adaptive search. */
    if(!m->p->v->fresh) return;
    for(int j=0;j<m->n;j++){
        GPath *p=m->p+j;
        if(p->n!=1 || p->shortest || p->early || p->slot>=0 || p->r->n!=1 ||
           p->r->lo!=1 || p->r->hi!=1) return;
        for(int k=0;k<2;k++){
            GVertex *v=p->v+k;
            if(v->anchors || v->seek[1] || (v->seek[0] && v->seek[0]->op!=X_CONST)) return;
            for(int t=0;t<v->n;t++) if(v->vals[t]->op!=X_CONST) return;
            key.signature[j][k]=v->slot;
            key.signature[j][2+k]=(v->slot<m->lo?4:0)|(v->seek[0]?2:0)|(v->label?1:0);
            /* A composite label still has a usable integer seed. Its
             * equality probe is independent of the label count. Only an
             * unkeyed composite scan is ineligible. */
            if(v->label && (v->label->n==1 || v->seek[0])){
                for(int z=0;z<v->label->n;z++)
                    key.card[j][k]+=gx_population(q->db,false,v->label->ids[z]);
            }
        }
        key.signature[j][4]=p->r->types[0]->kind;
        key.signature[j][5]=p->r->dir;
        key.card[j][2]=gx_population(q->db,true,p->r->types[0]->kind);
    }
    if(q->line && q->orders<4){
        cached=&q->line->plans[q->orders++];
        if(cached->n==m->n && cached->epoch==key.epoch &&
           cached->graph.generation==q->graph.generation && cached->graph.heap==q->graph.heap &&
           cached->graph.edges==q->graph.edges &&
           !memcmp(cached->signature,key.signature,sizeof(key.signature)) &&
           !memcmp(cached->card,key.card,sizeof(key.card))){
            q->info->plan_hits++;
            gp_apply(q,m,cached);
            return;
        }
        if(cached->n) q->info->invalidations++;
    }
    end=(1<<m->n)-1;
    dp=gxnew(GPState,end+1);
    dp[0].rows=1;
    for(int mask=0;mask<end;mask++){
        if(!dp[mask].rows) continue;
        for(int j=0;j<m->n;j++) if(!(mask&(1<<j))){
            GPath *p=m->p+j;
            GPState *dest=dp+(mask|(1<<j));
            for(int rev=0;rev<2;rev++){
                GVertex *a=p->v+rev,*b=p->v+!rev;
                bool bound=gp_known(m,mask,a->slot),into=gp_known(m,mask,b->slot);
                double seeds,degree,work,rows,base=key.card[j][rev];
                if(!bound && (mask || !base)) continue;
                seeds=bound || a->seek[0]?1.:base;
                degree=base?Max(1.,key.card[j][2]/base):4.;
                if(p->r->dir==2) degree*=2;
                if(into) degree=1.;
                rows=Min(1e15,dp[mask].rows*seeds*degree);
                work=dp[mask].cost+dp[mask].rows*seeds*(bound?0.2:1.)+rows;
                if(b->seek[0]) rows=Max(1.,rows/Max(1.,key.card[j][!rev]));
                q->info->candidates++;
                if(!dest->rows || work<dest->cost) *dest=(GPState){work,rows,j*2+rev};
            }
        }
    }
    if(!dp[end].rows) return;
    for(int j=m->n-1;j>=0;j--){
        key.seq[j]=dp[end].choice;
        end^=1<<(key.seq[j]/2);
    }
    if(cached) *cached=key;
    gp_apply(q,m,&key);
}
