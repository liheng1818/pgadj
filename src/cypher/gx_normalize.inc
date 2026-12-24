/* Normalize only deterministic, bound expressions. Joining MATCH scopes
 * would also join their EID exclusion sets, so keep one IR per MATCH. */
static GExpr *
gn_bool(GExpr *e)
{
    int n=0;
    if(e->op!=X_AND && e->op!=X_OR) return e;
    for(int i=0;i<e->n;i++){
        GExpr *x=e->a[i];
        if(x->op==X_CONST && x->constant.tag==GBOOL &&
           x->constant.i==(e->op==X_AND)) continue;
        e->a[n++]=x;
    }
    if(n==1) return e->a[0];
    e->n=n;
    return e;
}

/* Restrict equality-to-IN conversion to variable bindings. One side must
 * be introduced here, the other must be invariant in this MATCH. */
static GExpr *
gn_membership(GExpr *w,int lo)
{
    GExpr *lhs=NULL,*rhs,*test;
    int n;
    if(!w) return NULL;
    if(w->op==X_AND){
        for(int j=0;j<w->n;j++) w->a[j]=gn_membership(w->a[j],lo);
        return w;
    }
    if(w->op!=X_OP && w->op!=X_OR) return w;
    n=w->op==X_OR?w->n:1;
    if(!n || n>GX_MAX) return w;
    rhs=gexpr(X_LIST,n);
    for(int j=0;j<n;j++){
        GExpr *x=w->op==X_OR?w->a[j]:w;
        int i;
        if(x->op!=X_OP || !gxstr(x->name,"=") ||
           x->a[0]->op!=X_VAR || x->a[1]->op!=X_VAR) return w;
        i=x->a[0]->slot<lo;
        if(x->a[i]->slot<lo || x->a[1-i]->slot>=lo ||
           (lhs && lhs->slot!=x->a[i]->slot)) return w;
        lhs=x->a[i];rhs->a[j]=x->a[1-i];
    }
    test=gexpr(X_OP,2);test->name="IN";
    test->a[0]=lhs;test->a[1]=rhs;
    return test;
}

static void
gn_text(GQuery *q,GVertex *v,GExpr *w)
{
    if(!w || v->n || !v->fresh || !v->label || v->text) return;
    if(w->op==X_AND){
        for(int j=0;j<w->n;j++) gn_text(q,v,w->a[j]);
    }else if(w->op==X_OP && gxstr(w->name,"=")){
        for(int j=0;j<2;j++){
            GExpr *x=w->a[j],*value=w->a[1-j];
            if(x->op==X_PROP && x->a[0]->op==X_VAR && x->a[0]->slot==v->slot &&
               value->op==X_CONST && value->constant.tag==GSTR){
                GField *field=gfield(q,x->name);
                if(field && field->type==TEXTOID && !field->split){
                    v->text=value->constant.s;v->textatt=field->att;
                }
            }
        }
    }
}

/* Lower fixed anonymous chains to the same execution atoms as comma arms.
 * A continuation consumes the previous vertex slot without relabeling it.
 * Optional, path-producing and variable-length chains remain atomic. */
static void
gn_pattern(GQuery *q,GMatch *m)
{
    int n=0,at=0;
    GPath *atoms;
    bool split=!m->optional;
    for(int i=0;i<m->n;i++){
        GPath *p=m->p+i;
        n+=Max(1,p->n);
        if(p->shortest || p->slot>=0) split=false;
        for(int k=0;k<p->n;k++){
            GRel *r=p->r+k;
            if(r->lo!=1 || r->hi!=1) split=false;
            q->info->ir_edges++;
        }
    }
    q->info->ir_matches++;
    if(!split || n==m->n || n>GX_MAX || !pgadj_frontier_paths) return;
    atoms=gxnew(GPath,n);
    for(int i=0;i<m->n;i++){
        GPath *p=m->p+i;
        if(p->n<2){atoms[at++]=*p;continue;}
        for(int k=0;k<p->n;k++){
            GPath *a=atoms+at++;
            a->slot=-1;a->n=1;a->v=gxnew(GVertex,2);a->r=p->r+k;
            a->v[0]=k?(GVertex){.slot=p->v[k].slot}:p->v[k];
            a->v[1]=p->v[k+1];
            /* No early filter can observe later bindings. */
            a->bound=k+1==p->n?p->bound:
                (a->v[1].fresh?a->v[1].slot+1:(at>1?atoms[at-2].bound:m->lo));
        }
    }
    m->n=n;m->p=atoms;
}
