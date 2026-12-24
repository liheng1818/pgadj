/* Restrict sharing to a direct, immutable property read in the same row.
 * Aggregate states, DISTINCT sets and aliases stay independent. */
static GExpr *
gb_arg(GColumn *c)
{
    if(c->agg==AG_DERIVED || (c->agg && c->expr->star)) return NULL;
    return c->agg?c->expr->a[0]:c->expr;
}
static void
gb_share(GStage *s)
{
    for(int j=0;j<s->n;j++){
        GExpr *x=gb_arg(s->cols+j);
        if(!x || x->op!=X_PROP || x->a[0]->op!=X_VAR) continue;
        for(int k=0;k<j;k++){
            GExpr *y=gb_arg(s->cols+k);
            if(y && gn_same(x,y)){s->cols[j].share=k+1;break;}
        }
    }
}
typedef struct GTidKey {uint64 tid; int64 vid; int row;} GTidKey;
typedef struct GTidBatch {
    int col,step;
    bool selected[GX_MAX];
    MemoryContext ctx;
} GTidBatch;
static int
gb_tid_cmp(const void *a,const void *b)
{
    const GTidKey *x=a,*y=b;
    return (x->tid>y->tid)-(x->tid<y->tid);
}
static GTidBatch *
gb_columns(GQuery *q,GStage *s,GOutput *in)
{
    GTidBatch *b=NULL;
    int slot=-1;
    if(!pgadj_batch_tid || !in || in->n<32 || s->nm || s->limit>=0 || work_mem<256)
        return NULL;
    for(int i=0;i<s->n;i++){
        GExpr *x=gb_arg(s->cols+i);
        GField *field;
        int pos=-1;
        if(s->cols[i].share || !x || x->op!=X_PROP || x->a[0]->op!=X_VAR) continue;
        field=gfield(q,x->name);
        if(!field || gx_hot_field(q->db,false,field->att)) continue;
        if(slot<0){
            for(int j=0;j<in->stage->nout;j++)
                if(x->a[0]->slot==in->stage->cols[j].slot) pos=j;
            if(pos<0) continue;
            slot=x->a[0]->slot;
            b=MemoryContextAllocZero(q->batch,sizeof(*b));
            b->col=pos;
            b->step=Min(1024,(Size)work_mem*128/(sizeof(GTidKey)+sizeof(GV)*s->n));
            b->ctx=AllocSetContextCreate(q->batch,"pgadj TID window",ALLOCSET_SMALL_SIZES);
        }
        if(slot==x->a[0]->slot) b->selected[i]=true;
    }
    return b;
}
static void
gb_window(GQuery *q,GTidBatch *b,GStage *s,GOutput *in,int start)
{
    int n=Min(in->n-start,b->step);
    MemoryContext old;
    GTidKey *keys;
    bool valid=true;
    int unique=0;
    MemoryContextReset(b->ctx);
    old=MemoryContextSwitchTo(b->ctx);
    keys=gxnew(GTidKey,n);
    for(int j=0;j<s->n;j++)
        if(b->selected[j]) s->cols[j].window=gxnew(GV,n);
    for(int i=0;i<n;i++){
        GV v=in->rows[start+i]->v[b->col];
        if(v.tag && v.tag!=GNODE){valid=false;break;}
        keys[i]=(GTidKey){v.tag?gx_tid(q->db,v.i):0,v.tag?v.i:0,i};
    }
    if(valid) qsort(keys,n,sizeof(GTidKey),gb_tid_cmp);
    for(int i=0;valid && i<n;i++){
        GTidKey *key=keys+i;
        if(!key->vid) continue;
        if(!i || key->vid!=keys[i-1].vid) unique++;
        for(int j=0;j<s->n;j++) if(b->selected[j]){
            GColumn *c=s->cols+j;
            c->window[key->row]=i && key->vid==keys[i-1].vid ?
                c->window[keys[i-1].row] : gprop(q,gnode(key->vid),gb_arg(c)->name);
        }
        if(!(i&15) && MemoryContextMemAllocated(b->ctx,true)>(Size)work_mem*256) valid=false;
    }
    q->info->tid_bytes=Max(q->info->tid_bytes,MemoryContextMemAllocated(b->ctx,true));
    if(valid){
        if(!q->info->tid_windows) gop(q,"BatchVertexTID");
        q->info->tid_windows++;q->info->tid_keys+=unique;
    }else{
        for(int j=0;j<s->n;j++) s->cols[j].window=NULL;
        MemoryContextReset(b->ctx);
        q->info->restarts++;
    }
    MemoryContextSwitchTo(old);
}

/* Multiply independent fanouts for a global COUNT. Different relationship
 * types prove disjoint EID sets within a MATCH. Between separate MATCH
 * clauses reuse is legal. No filtering, grouping or correlated endpoints. */
static bool
gf_product(GQuery *q,GOutput *o,GOutput *in)
{
    GStage *s=o->stage;
    int count=0,source[GX_MAX],arm[GX_MAX];
    GRel *rels[GX_MAX];
    int64 totals[GX_MAX]={0};
    GV output[GX_MAX];
    if(!pgadj_factor || !in || !s->aggregate || !s->nm || s->where || s->distinct)
        return false;
    for(int j=0;j<s->n;j++){
        GColumn *c=s->cols+j;
        if(c->agg!=AG_COUNT || c->expr->distinct) return false;
        arm[j]=c->expr->star?-1:-2;
        if(arm[j]==-2 && c->expr->a[0]->op!=X_VAR) return false;
    }
    for(int m=0;m<s->nm;m++){
        GMatch *match=s->m[m];
        if(match->optional || match->unwind || match->where || count+match->n>GX_MAX) return false;
        for(int i=0;i<match->n;i++){
            GPath *p=match->p+i;
            int pos=-1;
            if(!gf_step(p) || p->r->n!=1 || p->v->fresh || !p->v[1].fresh ||
               p->v->label || p->v->n || p->v[1].label || p->v[1].n) return false;
            for(int k=0;k<i;k++)
                if(match->p[k].r->types[0]->kind==p->r->types[0]->kind) return false;
            for(int k=0;k<in->stage->nout;k++)
                if(in->stage->cols[k].slot==p->v->slot) pos=k;
            if(pos<0) return false;
            source[count]=pos;rels[count]=p->r;
            for(int j=0;j<s->n;j++) if(arm[j]==-2){
                int slot=s->cols[j].expr->a[0]->slot;
                if(slot==p->v[1].slot || slot==p->r->slot) arm[j]=count;
            }
            count++;
        }
    }
    if(count<2) return false;
    for(int j=0;j<s->n;j++) if(arm[j]==-2) return false;
    for(int i=0;i<in->n;i++){
        int64 product=1;
        for(int k=0;k<count && product;k++){
            GRel *r=rels[k];
            GV v=in->rows[i]->v[source[k]];
            int n;
            if(!v.tag){product=0;break;}
            gxneed(v.tag==GNODE,"pattern expects a vertex");
            n=gx_degree(q->db,v.i,r->types[0]->kind,r->dir,INT_MAX);
            gxneed(n<INT_MAX && !pg_mul_s64_overflow(product,n,&product),"count overflow");
        }
        for(int j=0;j<s->n;j++)
            gxneed(!pg_add_s64_overflow(totals[j],product,totals+j),"count overflow");
        q->info->factored++;q->info->products+=product;
    }
    gop(q,"FactorizedCount");
    for(int j=0;j<s->n;j++) output[j]=gint(totals[j]);
    gready(q,o,output);q->info->groups++;
    return true;
}
