/* Backwards liveness after binding. A slot is unique even across WITH.
 * Payload means a property can be observed, not just edge identity. */
enum { GD_VALUE=1,GD_PROP=2,GD_LEN=4,GD_NULL=8,GD_SET=16 };
static void gd_match(GQuery *,GMatch *);
static void gd_expr(GQuery *q,GExpr *e,unsigned demand)
{
    if(!e) return;
    check_stack_depth();
    if(e->op==X_VAR){q->need[e->slot]|=demand;return;}
    if(e->op==X_QUANT){
        gd_expr(q,e->a[1],GD_VALUE);
        gd_expr(q,e->a[0],GD_VALUE|q->need[e->slot]);
        return;
    }
    if(e->op==X_COMP || e->op==X_REDUCE){
        gd_expr(q,e->a[2],demand);
        if(e->op==X_COMP){
            gd_expr(q,e->a[1],GD_VALUE);
            gd_expr(q,e->a[0],GD_VALUE|q->need[e->slot]|(e->a[2]?0:demand));
        }else{
            /* A value can flow through the accumulator on later iterations. */
            gd_expr(q,e->a[2],demand|q->need[e->slot]);
            gd_expr(q,e->a[0],demand|q->need[e->slot]);
            gd_expr(q,e->a[1],GD_VALUE|q->need[e->elem]);
        }
        return;
    }
    if(e->op==X_OP && gxstr(e->name,"IN") && e->a[1]->op==X_VAR){
        gd_expr(q,e->a[0],GD_VALUE);
        q->need[e->a[1]->slot]|=GD_SET;
        return;
    }
    if(e->op==X_NULL) demand=GD_NULL;
    if(pgadj_predicate_cache && e->op==X_OP && e->n==2 &&
       (gxstr(e->name,"=") || gxstr(e->name,"<>") || gxstr(e->name,"<") ||
        gxstr(e->name,">") || gxstr(e->name,"<=") || gxstr(e->name,">="))){
        for(int i=0;i<2;i++){
            GExpr *p=e->a[i];
            if(p->op==X_PROP && p->a[0]->op==X_VAR && e->a[1-i]->op==X_CONST)
                e->cache_var=p->a[0]->slot+1;
        }
    }
    if(e->op==X_PROP) demand|=GD_PROP;
    if(e->op==X_CALL){
        if(gxstr(e->name,"length")) demand=GD_LEN;
        else if(gxstr(e->name,"nodes") || gxstr(e->name,"type") ||
                gxstr(e->name,"startnode") || gxstr(e->name,"endnode")) demand=GD_VALUE;
    }
    for(int i=0;i<e->n;i++) gd_expr(q,e->a[i],demand);
    if(e->sub) gd_match(q,e->sub);
}
static void gd_match(GQuery *q,GMatch *m)
{
    if(m->unwind){gd_expr(q,m->unwind,GD_VALUE|q->need[m->lo]);return;}
    gd_expr(q,m->where,GD_VALUE);
    for(int j=m->n-1;j>=0;j--){
        GPath *p=m->p+j;
        unsigned d=p->slot<0?0:q->need[p->slot];
        if(!d && !p->shortest && p->slot>=0){
            p->slot=-1;
            if(m->n==1 && p->n>1 && !m->optional){
                q->info->ir_edges-=p->n;q->info->ir_matches--;
                gn_pattern(q,m);
            }
        }
        p->length_only=d==GD_LEN || d==(GD_LEN|GD_NULL);
        gd_expr(q,p->early,GD_VALUE);
        for(int k=p->n;k>=0;k--){
            GVertex *v=p->v+k;
            q->need[v->slot]|=GD_VALUE;
            for(int i=0;i<v->n;i++) gd_expr(q,v->vals[i],GD_VALUE);
            gd_expr(q,v->anchors,GD_VALUE);
            if(k){
                GRel *r=p->r+k-1;
                unsigned edge=r->slot<0?0:q->need[r->slot];
                r->payload=((d|edge)&GD_PROP)!=0;
                if(r->slot>=0 && !r->payload) q->info->skipped_payloads++;
            }
        }
    }
}
/* A fixed relationship can reject a row before either endpoint
 * property access or a subsequent expansion. Only deterministic, mapped
 * integer comparisons are safe here. Keep the original WHERE as a recheck. */
static void
gd_edge_tests(GQuery *q,GMatch *m)
{
    GExpr *w=m->where;
    if(!w || w->op!=X_OP || w->n!=2 || m->optional || m->unwind ||
       !(gxstr(w->name,"<") || gxstr(w->name,"<=") || gxstr(w->name,">") ||
         gxstr(w->name,">=") || gxstr(w->name,"=") || gxstr(w->name,"<>"))) return;
    for(int j=0;j<m->n;j++){
        GPath *p=m->p+j;
        GRel *r=p->r;
        if(p->shortest || p->n!=1 || r->slot<0 || r->lo!=1 || r->hi!=1 || !r->payload) continue;
        for(int k=0;k<2;k++){
            GExpr *x=w->a[k],*c=w->a[1-k];
            bool mapped=true;
            if(c->op!=X_CONST || c->constant.tag!=GINT || x->op!=X_PROP ||
               x->a[0]->op!=X_VAR || x->a[0]->slot!=r->slot) continue;
            for(int t=0;t<r->n;t++)
                if(!r->types[t]->att || !gxstr(x->name,r->types[t]->field)) mapped=false;
            if(mapped){r->edge_test=w;gop(q,"EdgePropertyFilter");}
        }
    }
}
static void gd_plan(GQuery *q,List *stages)
{
    for(int k=list_length(stages)-1;k>=0;k--){
        GStage *s=list_nth(stages,k);
        gd_expr(q,s->where,GD_VALUE);
        gd_expr(q,s->leading,GD_VALUE);
        for(int i=0;i<s->nsort;i++) gd_expr(q,s->sort[i],GD_VALUE);
        for(int i=0;i<s->n;i++){
            GColumn *c=s->cols+i;
            unsigned d=q->need[c->slot];
            if(d==GD_SET){
                /* Membership demand never passes through another projection,
                 * a DISTINCT barrier, order, or an intervening aggregate. */
                if(s->n==1 && c->agg==AG_COLLECT && k+1<list_length(stages))
                    s->membership=true;
                d=GD_VALUE;
            }
            if(!d && k+1<list_length(stages) && !s->aggregate && !s->distinct &&
               (c->expr->op==X_VAR || (c->expr->op==X_PROP && c->expr->a[0]->op==X_VAR))){
                c->expr=gexpr(X_CONST,0);
                q->info->pruned_cols++;
            }else gd_expr(q,c->expr,d?d:GD_VALUE);
        }
        for(int i=s->nm-1;i>=0;i--){
            gd_match(q,s->m[i]);
            gp_order(q,s->m[i]);
            if(!q->writing && pgadj_traversal_filters) gd_edge_tests(q,s->m[i]);
        }
    }
}
