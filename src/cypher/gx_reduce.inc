/* If the prefix type cannot reappear in the suffix, the prefix EID is
 * irrelevant to suffix expansion. Carry one (middle VID, group) per edge,
 * including duplicates. Radix order improves NODE locality without changing
 * group order, even when one source spans several batches. */
typedef struct GMiddle { uint64 id; int group; } GMiddle;
static void
gf_flush(GQuery *q,GOutput *in,int list,GMiddle *items,GMiddle *tmp,
         int n,GTrailCursor *cursor,int64 *counts)
{
    uint64 maxid=0,keys[256];
    int until=0;
    for(int i=0;i<n;i++) maxid|=items[i].id;
    for(unsigned shift=0;maxid;shift+=11,maxid>>=11){
        int offset[2048]={0},sum=0;
        GMiddle *swap=items;
        CHECK_FOR_INTERRUPTS();
        for(int i=0;i<n;i++) offset[(items[i].id>>shift)&2047]++;
        for(int i=0;i<2048;i++){int count=offset[i];offset[i]=sum;sum+=count;}
        for(int i=0;i<n;i++) tmp[offset[(items[i].id>>shift)&2047]++]=items[i];
        items=tmp;tmp=swap;
    }
    q->info->batches++;
    for(int i=0;i<n;){
        int j=i+1;
        int64 dest;
        if(pgadj_sorted_routes && n>=256 && i==until){
            int size=0;
            while(until<n && size<lengthof(keys)){
                uint64 id=items[until].id;
                keys[size++]=id;
                while(until<n && items[until].id==id) until++;
            }
            gx_trail_stage(cursor,keys,size);
        }
        while(j<n && items[j].id==items[i].id) j++;
        gx_trail_begin(cursor,items[i].id);
        while((dest=gx_trail_next(cursor))!=0){
            for(int k=i;k<j;k++){
                int pos=items[k].group;
                GList *set=in->rows[pos]->v[list].l;
                gcheck(q);
                q->info->probes++;
                if(gcontains(set,gnode(dest))){
                    if(counts[pos]==PG_INT64_MAX) invalid("pgadj: count overflow");
                    counts[pos]++;
                    q->info->hash_hits++;
                }
            }
        }
        i=j;
    }
}

static int64 *
gf_batch_count(GQuery *q,GOutput *in,int group,int list,int n,int *types,int *dirs)
{
    GTrailCursor *prefix,*suffix;
    int cap,used=0;
    int64 *counts;
    GMiddle *items,*tmp;
    int64 budget=(int64)work_mem*512-(int64)in->n*sizeof(int64);
    if(!pgadj_trail_batch || n<2 || in->n<2 || budget<32768) return NULL;
    for(int j=1;j<n;j++) if(types[j]==types[0]) return NULL;
    cap=Min((int64)262144,budget/(2*(int64)sizeof(GMiddle)));
    /* Avoid allocating and clearing a full frontier for tiny inputs.
     * Both radix arrays are write-before-read on the used prefix. */
    if(in->n<256) cap=Min(cap,Max(1024,in->n*64));
    counts=gxnew(int64,in->n);
    items=palloc(sizeof(GMiddle)*cap);
    tmp=palloc(sizeof(GMiddle)*cap);
    prefix=gx_trail_open(q->db,1,types,dirs);
    suffix=gx_trail_open(q->db,n-1,types+1,dirs+1);
    for(int i=0;i<in->n;i++){
        GV *v=in->rows[i]->v;
        int64 id;
        gcheck(q);
        if(!v[list].l->n) continue;
        gx_trail_begin(prefix,v[group].i);
        while((id=gx_trail_next(prefix))!=0){
            items[used++]=(GMiddle){id,i};
            if(used==cap){
                gf_flush(q,in,list,items,tmp,used,suffix,counts);
                used=0;
            }
        }
    }
    if(used) gf_flush(q,in,list,items,tmp,used,suffix,counts);
    pfree(items);pfree(tmp);
    return counts;
}

/* An already grouped key and its collected set are unique. A subsequent
 * optional path can count matching trails without creating intermediate
 * rows or a second hash table. Empty groups still produce a zero. */
static bool
gf_reduce(GQuery *q,GOutput *o,GOutput *in)
{
    GStage *s=o->stage,*prior;
    GMatch *m;
    GPath *p;
    GExpr *test,*residual=NULL;
    GPath chain={0};
    GTrailCursor *cursor;
    int64 *counts;
    int types[GX_MAX],dirs[GX_MAX];
    int group=-1,list=-1;
    bool key=false;
    if(!pgadj_frontier_paths || !in || !s->aggregate || s->distinct ||
       s->nsort || s->where || s->nm!=1 || s->n<2) return false;
    prior=in->stage;
    if(!prior->aggregate) return false;
    m=s->m[0];
    if(!m->optional || !m->where) return false;
    p=m->p;
    if(m->n>1){
        chain.n=m->n;chain.slot=-1;
        chain.v=gxnew(GVertex,chain.n+1);chain.r=gxnew(GRel,chain.n);
        chain.v[0]=*p->v;
        for(int i=0;i<chain.n;i++){
            GPath *part=m->p+i;
            if(!gf_step(part) || part->v->slot!=chain.v[i].slot ||
               part->v->fresh || part->v->n || part->v->label) return false;
            chain.v[i+1]=part->v[1];chain.r[i]=*part->r;
        }
        p=&chain;
    }
    if(!p->n || p->shortest || p->slot>=0 || p->v->fresh) return false;
    test=m->where;
    if(test->op==X_AND && test->n==2){
        int j=gexternal(test->a[0],m->lo)?0:1;
        residual=test->a[j];
        if(!gexternal(residual,m->lo)) return false;
        test=test->a[1-j];
    }
    if(test->op!=X_OP || !gxstr(test->name,"IN") || test->a[0]->op!=X_VAR ||
       test->a[0]->slot!=p->v[p->n].slot || test->a[1]->op!=X_VAR) return false;
    for(int i=0;i<prior->n;i++){
        GColumn *c=prior->cols+i;
        if(c->agg==AG_COLLECT && c->slot==test->a[1]->slot) list=i;
        if(!c->agg){
            if(c->slot==p->v->slot) group=i;
            else if(c->expr->op!=X_CONST){
                bool dependent=false;
                for(int j=0;j<prior->n;j++){
                    GColumn *keycol=prior->cols+j;
                    if(keycol->slot==p->v->slot && keycol->expr->op==X_VAR &&
                       c->expr->op==X_PROP && c->expr->a[0]->op==X_VAR &&
                       c->expr->a[0]->slot==keycol->expr->slot) dependent=true;
                }
                if(!dependent) return false;
            }
        }
    }
    if(group<0 || list<0) return false;
    /* A fresh vertex is non-null on every successful trail. Multiple
     * counts on such vertices can share one accumulator per input key. */
    for(int i=0;i<s->n;i++){
        GColumn *c=s->cols+i;
        GExpr *x=c->expr;
        if(!c->agg){
            if(x->op==X_VAR && x->slot==p->v->slot) key=true;
            else if(x->op!=X_CONST && !(x->op==X_PROP && x->a[0]->op==X_VAR &&
                    x->a[0]->slot==p->v->slot)) return false;
        }else{
            bool counted=false;
            if(c->agg!=AG_COUNT || x->star || x->distinct || x->a[0]->op!=X_VAR) return false;
            for(int j=1;j<=p->n;j++) if(p->v[j].slot==x->a[0]->slot) counted=true;
            if(!counted) return false;
        }
    }
    if(!key) return false;
    for(int j=0;j<=p->n;j++){
        GVertex *v=p->v+j;
        if(v->label || v->n || (j && !v->fresh)) return false;

        if(j<p->n){
            GRel *r=p->r+j;
            if(r->n!=1 || r->lo!=1 || r->hi!=1 || r->slot>=0) return false;
            types[j]=r->types[0]->kind;dirs[j]=r->dir;
        }
    }
    for(int j=0;j<in->n;j++) if(in->rows[j]->v[group].tag!=GNODE) return false;
    counts=gf_batch_count(q,in,group,list,p->n,types,dirs);
    if(counts) gop(q,"BatchByVertex");
    cursor=counts?NULL:gx_trail_open(q->db,p->n,types,dirs);
    gop(q,"GroupedTrailCount");
    for(int j=0;j<in->n;j++){
        GV *row=in->rows[j]->v;
        GList *set=row[list].l;
        GV output[GX_MAX];
        int64 n=counts?counts[j]:0,id;
        gcheck(q);
        if(!counts && set->n){
            gx_trail_begin(cursor,row[group].i);
            while((id=gx_trail_next(cursor))!=0){
                q->info->probes++;
                if(gcontains(set,gnode(id))){
                    if(n==PG_INT64_MAX) invalid("pgadj: count overflow");
                    n++;
                    q->info->hash_hits++;
                }
            }
        }
        gassign(q,prior,row);
        if(residual && n && !gfilter(q,residual)) n=0;
        for(int k=0;k<s->n;k++)
            output[k]=s->cols[k].agg?gint(n):geval(q,s->cols[k].expr);
        q->info->groups++;
        q->info->reduced++;
        gready(q,o,output);
    }
    return true;
}
