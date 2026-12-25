/* A row may carry a vertex instead of a non-ordering property until
 * LIMIT and SKIP have selected the winners. Require an actual MATCH
 * binding and leave computed, shared and dynamic expressions alone. */
static void
gi_late_plan(GQuery *q,GStage *s)
{
    bool needed[GX_SLOTS]={0},vertex[GX_SLOTS]={0};
    if(!s->nm || s->where || s->limit<=0 || !s->nsort || s->distinct || s->aggregate) return;
    for(int i=0;i<s->nsort;i++){
        GExpr *e=s->sort[i];
        if(e->op==X_CALL && gxstr(e->name,"tointeger") && e->n==1) e=e->a[0];
        if(e->op==X_PROP) e=e->a[0];
        if(e->op!=X_VAR) return;
        needed[e->slot]=true;
    }
    for(int i=0;i<s->nm;i++){
        GMatch *m=s->m[i];
        for(int j=0;j<m->n;j++){
            GPath *p=m->p+j;
            for(int k=0;k<=p->n;k++) if(p->v[k].fresh) vertex[p->v[k].slot]=true;
        }
    }
    for(int i=0;i<s->n;i++){
        GColumn *c=s->cols+i;
        GExpr *x=c->expr;
        bool shared=false;
        if(needed[c->slot] || c->share || x->op!=X_PROP || x->a[0]->op!=X_VAR ||
           !vertex[x->a[0]->slot] || !gfield(q,x->name)) continue;
        for(int j=i+1;j<s->n;j++) if(s->cols[j].share==i+1) shared=true;
        if(!shared) c->late=s->late=true;
    }
    if(s->late) gop(q,"LateTopKProperties");
}
static void
gi_late_resolve(GQuery *q,GOutput *o)
{
    GStage *s=o->stage;
    MemoryContext old=MemoryContextSwitchTo(o->ctx);
    for(int i=0;i<o->n;i++){
        GV *row=o->rows[i]->v;
        gcheck(q);
        for(int j=0;j<s->n;j++) if(s->cols[j].late){
            row[j]=gprop(q,row[j],s->cols[j].expr->name);
            q->info->late_reads++;
        }
    }
    MemoryContextSwitchTo(old);
}
