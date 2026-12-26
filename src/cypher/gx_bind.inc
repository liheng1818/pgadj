/* Compile names into scan-local slots. WITH defines a new namespace.
 * ORDER BY can also see the input expressions from the current projection. */
enum { X_CONST,X_VAR,X_PROP,X_CALL,X_OP,X_NOT,X_OR,X_AND,X_NULL,X_CASE,X_LIST,
       X_MAP,X_ELEMENT,X_STRING,X_COMP,X_REDUCE,X_EXISTS,X_PATTERN,X_QUANT,X_SLICE };
enum { AG_NONE,AG_COUNT,AG_COLLECT,AG_SUM,AG_MIN,AG_MAX,AG_HEAD,AG_AVG,AG_DERIVED };
static GExpr *gbind(GQuery *,Node *);
static GMatch *gbmatch(GQuery *,List *,Node *,bool);
static int gslot(GQuery *q,const char *name)
{
    if(name) for(int j=q->ns-1;j>=0;j--)
        if(gxstr(q->scope[j].name,name)) return q->scope[j].slot;
    return -1;
}
static int gallocslot(GQuery *q)
{
    gxneed(q->nv<GX_SLOTS,"too many variables");
    return q->nv++;
}
static int gdeclare(GQuery *q,char *name)
{
    int slot=gallocslot(q);
    if(name){
        gxneed(q->ns<GX_SLOTS,"scope too large");
        q->scope[q->ns++]=(GSymbol){name,slot};
    }
    return slot;
}
static GExpr *gexpr(int op,int n)
{
    GExpr *x=gxnew(GExpr,1);
    x->op=op;
    x->n=n;
    if(n) x->a=gxnew(GExpr *,n);
    return x;
}
#include "gx_normalize.inc"
static GExpr *gargs(GQuery *q,int op,List *l)
{
    GExpr *e=gexpr(op,list_length(l));
    ListCell *c;
    int j=0;
    foreach(c,l) e->a[j++]=gbind(q,lfirst(c));
    return gn_bool(e);
}
static GExpr *gbop(GQuery *q,A_Expr_Kind kind,List *name,Node *left,Node *right)
{
    GExpr *e=gexpr(X_OP,2);
    gxneed(list_length(name)==1 && IsA(linitial(name),String) && left && right,"unsupported operator");
    e->name=kind==AEXPR_IN?"IN":strVal(linitial(name));
    /* The parser encodes unary minus as 0 - x. The positive magnitude
     * of INT64_MIN cannot be parsed as a signed integer on its own. */
    if(gxstr(e->name,"-") && IsA(left,A_Const) && IsA(right,A_Const)){
        A_Const *l=(A_Const *)left,*r=(A_Const *)right;
        if(!l->isnull && !r->isnull && IsA(&l->val,Integer) && !intVal(&l->val) &&
           IsA(&r->val,Float) && gxstr(((Float *)&r->val)->fval,"9223372036854775808")){
            e=gexpr(X_CONST,0);
            e->constant=gint(PG_INT64_MIN);
            return e;
        }
    }
    e->a[0]=gbind(q,left); e->a[1]=gbind(q,right);
    return e;
}
static GExpr *gbind(GQuery *q,Node *n)
{
    GExpr *e;
    check_stack_depth();
    if(!n) return NULL;
    if(IsA(n,A_Const)){
        A_Const *a=(A_Const *)n;
        e=gexpr(X_CONST,0);
        if(a->isnull) return e;
        if(IsA(&a->val,Integer)) e->constant=gint(intVal(&a->val));
        else if(IsA(&a->val,String)) e->constant=gtext(strVal(&a->val));
        else if(IsA(&a->val,Boolean)) e->constant=gbool(boolVal(&a->val));
        else if(IsA(&a->val,Float)){
            char *s=((Float *)&a->val)->fval;
            e->constant=strpbrk(s,".eE")?greal(float8in_internal(s,NULL,"double precision",s,NULL)):gint(pg_strtoint64(s));
        }else invalid("pgadj: unsupported constant");
        return e;
    }
    if(is_ag_node(n,cypher_param)){
        char *key=((cypher_param *)n)->name;
        for(int i=0;i<q->np;i++) if(gxstr(q->params[i],key)){
            e=gexpr(X_CONST,0);
            e->constant=q->param[i];
            return e;
        }
        invalid("pgadj: missing parameter $%s",key);
    }
    if(IsA(n,ColumnRef)){
        char *name=variable(n);
        e=gexpr(X_VAR,0); e->slot=gslot(q,name);
        gxneed(e->slot>=0,"unknown variable %s",name);
        return e;
    }
    if(is_ag_node(n,cypher_string_match)){
        cypher_string_match *x=(cypher_string_match *)n;
        e=gexpr(X_STRING,2);e->slot=x->operation;
        e->a[0]=gbind(q,x->lhs);e->a[1]=gbind(q,x->rhs);
        return e;
    }
    if(IsA(n,A_Indirection)){
        A_Indirection *i=(A_Indirection *)n;
        ListCell *c;
        e=gbind(q,i->arg);
        foreach(c,i->indirection){
            GExpr *outer;
            if(IsA(lfirst(c),A_Indices)){
                A_Indices *idx=lfirst(c);
                gxneed(idx->uidx || (idx->is_slice && idx->lidx),"empty list slice");
                outer=gexpr(idx->is_slice?X_SLICE:X_ELEMENT,idx->is_slice?3:2);
                outer->a[0]=e;outer->a[1]=gbind(q,idx->uidx);
                if(idx->is_slice) outer->a[2]=gbind(q,idx->lidx);
                e=outer;continue;
            }
            outer=gexpr(X_PROP,1);
            gxneed(IsA(lfirst(c),String),"unsupported indirection");
            outer->name=strVal(lfirst(c));outer->a[0]=e;
            e=outer;
        }
        return e;
    }
    if(IsA(n,A_Expr)){
        A_Expr *a=(A_Expr *)n;
        return gbop(q,a->kind,a->name,a->lexpr,a->rexpr);
    }
    if(is_ag_node(n,cypher_comparison_aexpr)){
        cypher_comparison_aexpr *a=(cypher_comparison_aexpr *)n;
        return gbop(q,a->kind,a->name,a->lexpr,a->rexpr);
    }
    if(IsA(n,BoolExpr)){
        BoolExpr *b=(BoolExpr *)n;
        return gargs(q,b->boolop==NOT_EXPR?X_NOT:b->boolop==OR_EXPR?X_OR:X_AND,b->args);
    }
    if(is_ag_node(n,cypher_comparison_boolexpr)){
        cypher_comparison_boolexpr *b=(cypher_comparison_boolexpr *)n;
        return gargs(q,b->boolop==OR_EXPR?X_OR:X_AND,b->args);
    }
    if(IsA(n,NullTest)){
        NullTest *t=(NullTest *)n;
        e=gexpr(X_NULL,1);e->a[0]=gbind(q,(Node *)t->arg);e->slot=t->nulltesttype==IS_NOT_NULL;
        return e;
    }
    if(IsA(n,FuncCall)){
        FuncCall *f=(FuncCall *)n;
        bool qualified=list_length(f->funcname)==2;
        gxneed((qualified || list_length(f->funcname)==1) && IsA(linitial(f->funcname),String) &&
               IsA(llast(f->funcname),String),"invalid function");
        e=gargs(q,X_CALL,f->args);
        e->name=pstrdup(strVal(linitial(f->funcname)));
        for(char *x=e->name;*x;x++) *x=pg_ascii_tolower((unsigned char)*x);
        if(qualified && gt_kind(e->name) && !f->agg_star && !f->agg_distinct){
            char *suffix=pstrdup(strVal(llast(f->funcname)));
            for(char *x=suffix;*x;x++) *x=pg_ascii_tolower((unsigned char)*x);
            if((e->n<=1 && (gxstr(suffix,"statement") || gxstr(suffix,"transaction") || gxstr(suffix,"realtime"))) ||
               (gxstr(e->name,"datetime") && ((gxstr(suffix,"fromepoch") && e->n==2) ||
                                               (gxstr(suffix,"fromepochmillis") && e->n==1)))){
                e->elem=gt_kind(e->name);e->name=suffix;
                return e;
            }
        }
        if(qualified && gxstr(e->name,"duration")){
            char *part=pstrdup(strVal(llast(f->funcname)));
            for(char *x=part;*x;x++) *x=pg_ascii_tolower((unsigned char)*x);
            gxneed(e->n==2 && !f->agg_star && !f->agg_distinct &&
                   (gxstr(part,"between") || gxstr(part,"inmonths") ||
                    gxstr(part,"indays") || gxstr(part,"inseconds")),"invalid duration function");
            e->name=part;
            return e;
        }
        if(qualified){
            gxneed(!pg_strcasecmp(strVal(llast(f->funcname)),"truncate") &&
                   gt_kind(e->name) && (e->n==2 || e->n==3) && !f->agg_distinct && !f->agg_star,
                   "unsupported qualified function");
            e->elem=gt_kind(e->name);
            e->name="truncate";
            return e;
        }
        e->distinct=f->agg_distinct; e->star=f->agg_star;
        {
            static const char *const functions[]={
                "count","collect","min","max","sum","avg","type","head","size","nodes","relationships",
                "length","startnode","endnode","tointeger","tofloat","floor","datetime","coalesce",
                "range","last","tail","reverse","toboolean","tostring","toupper","tolower","trim",
                "abs","ceil","round","sqrt","sign","id","properties","keys","labels",
                "date","time","localtime","localdatetime","rand","substring","split","duration"
            };
            unsigned j=0;
            while(j<lengthof(functions) && !gxstr(functions[j],e->name)) j++;
            gxneed(j<lengthof(functions),"unsupported function %s",e->name);
            gxneed(!e->distinct || (j<6 && !e->star),"invalid DISTINCT");
            gxneed(e->star?(j==0 && !e->n):(gxstr(e->name,"coalesce")?e->n>0:
                   gt_kind(e->name)?e->n<=1:gxstr(e->name,"rand")?e->n==0:gxstr(e->name,"split")?e->n==2:
                   (gxstr(e->name,"range") || gxstr(e->name,"substring"))?(e->n==2 || e->n==3):e->n==1),
                   "invalid arguments to %s",e->name);
        }
        return e;
    }
    if(IsA(n,CoalesceExpr)){
        e=gargs(q,X_CALL,((CoalesceExpr *)n)->args);
        e->name="coalesce";return e;
    }
    if(IsA(n,CaseExpr)){
        CaseExpr *a=(CaseExpr *)n;
        int j=1;
        ListCell *c;
        e=gexpr(X_CASE,2+2*list_length(a->args));
        e->a[0]=gbind(q,(Node *)a->arg);
        foreach(c,a->args){
            CaseWhen *v=lfirst(c);
            e->a[j++]=gbind(q,(Node *)v->expr);
            e->a[j++]=gbind(q,(Node *)v->result);
        }
        e->a[j]=gbind(q,(Node *)a->defresult);
        return e;
    }
    if(is_ag_node(n,cypher_list)) return gargs(q,X_LIST,((cypher_list *)n)->elems);
    if(is_ag_node(n,cypher_map)){
        List *a=((cypher_map *)n)->keyvals;
        int nkeys=list_length(a)/2;
        e=gexpr(X_MAP,nkeys);e->n=0;
        e->keys=gxnew(char *,nkeys+1);
        for(int i=0;i<nkeys;i++){
            char *name=strVal(list_nth(a,i*2));
            GExpr *value=gbind(q,list_nth(a,i*2+1));
            int j=0;
            while(j<e->n && strcmp(name,e->keys[j])>0) j++;
            if(j==e->n || !gxstr(e->keys[j],name)){
                memmove(e->keys+j+1,e->keys+j,(e->n-j)*sizeof(char *));
                memmove(e->a+j+1,e->a+j,(e->n-j)*sizeof(GExpr *));
                e->n++;
            }
            e->keys[j]=name;e->a[j]=value;
        }
        return e;
    }
    if(IsA(n,SubLink)){
        SubLink *s=(SubLink *)n;
        Node *sub=s->subselect;
        int save=q->ns;
        if(s->subLinkType==ARRAY_SUBLINK) return gbind(q,sub);
        gxneed(s->subLinkType==EXISTS_SUBLINK,"unsupported subquery");
        e=gexpr(X_EXISTS,0);
        if(is_ag_node(sub,cypher_sub_pattern))
            e->sub=gbmatch(q,((cypher_sub_pattern *)sub)->pattern,NULL,false);
        else{
            cypher_sub_query *sq=(cypher_sub_query *)sub;
            cypher_match *m;
            gxneed(is_ag_node(sub,cypher_sub_query) && sq->kind==CSP_EXISTS &&
                   list_length(sq->query)==1 && is_ag_node(linitial(sq->query),cypher_match),
                   "EXISTS requires one MATCH clause");
            m=linitial(sq->query);
            gxneed(!m->optional,"optional MATCH in EXISTS is not supported");
            e->sub=gbmatch(q,m->pattern,m->where,false);
        }
        q->ns=save;
        return e;
    }
    if(is_ag_node(n,cypher_predicate_function)){
        cypher_predicate_function *pred=(cypher_predicate_function *)n;
        int save=q->ns;
        e=gexpr(X_QUANT,2);
        e->elem=pred->kind;
        e->a[0]=gbind(q,pred->expr);
        e->slot=gdeclare(q,pred->varname);
        e->a[1]=gbind(q,pred->where);
        q->ns=save;
        return e;
    }
    if(is_ag_node(n,cypher_list_comprehension)){
        cypher_list_comprehension *a=(cypher_list_comprehension *)n;
        int save=q->ns;
        e=gexpr(a->varname?X_COMP:X_PATTERN,3);
        if(a->varname){
            e->a[0]=gbind(q,a->expr);
            e->slot=gdeclare(q,a->varname);
            e->a[1]=gbind(q,a->where);
        }else e->sub=gbmatch(q,list_make1(a->expr),a->where,false);
        e->a[2]=gbind(q,a->mapping_expr);
        q->ns=save;
        return e;
    }
    if(is_ag_node(n,cypher_reduce)){
        cypher_reduce *r=(cypher_reduce *)n;
        int save=q->ns;
        e=gexpr(X_REDUCE,3);
        e->a[0]=gbind(q,r->init_expr);e->a[1]=gbind(q,r->list_expr);
        e->slot=gdeclare(q,r->acc_varname);e->elem=gdeclare(q,r->elem_varname);
        e->a[2]=gbind(q,r->body_expr);
        q->ns=save;
        return e;
    }
    invalid("pgadj: unsupported read expression %d",nodeTag(n));
    return NULL;
}

/* Derive safe seed probes from equality conjuncts. Each branch of an OR
 * has to bind the same key. The full predicate is always checked again. */
static bool gexternal(GExpr *x,int n)
{
    if(!x || x->sub) return false;
    if(x->op==X_VAR) return x->slot<n;
    for(int i=0;i<x->n;i++) if(!gexternal(x->a[i],n)) return false;
    return true;
}
static GExpr *gprobe(GQuery *q,GVertex *v,GExpr *cond,int n)
{
    if(!cond || !v->label) return NULL;
    if(cond->op==X_AND){
        for(int i=0;i<cond->n;i++){
            GExpr *test=gprobe(q,v,cond->a[i],n);
            if(test) return test;
        }
    }
    if(cond->op==X_OP && gxstr(cond->name,"=")){
        for(int j=0;j<2;j++){
            GExpr *a=cond->a[j],*b=cond->a[1-j];
            GField *f;
            if(a->op!=X_PROP || a->a[0]->op!=X_VAR || a->a[0]->slot!=v->slot) continue;
            f=gfield(q,a->name);
            if(f && f->att==v->label->key && f->type==INT8OID && gexternal(b,n)) return b;
        }
    }
    return NULL;
}
static void gbvertex(GQuery *q,GVertex *v,cypher_node *a)
{
    gxneed(is_ag_node(a,cypher_node) && !a->use_equals,"invalid vertex");
    gxneed(!a->second_label,"compound labels currently require CREATE");
    v->label=glabel(q,a->label);
    v->slot=gslot(q,a->name);
    if(a->props){
        List *kv;
        gxneed(is_ag_node(a->props,cypher_map),"expected vertex map");
        kv=((cypher_map *)a->props)->keyvals;
        v->n=list_length(kv)/2;
        v->keys=gxnew(char *,v->n+1);
        v->vals=gxnew(GExpr *,v->n+1);
        for(int j=0;j<v->n;j++){
            GField *f;
            v->keys[j]=strVal(list_nth(kv,2*j));
            f=gfield(q,v->keys[j]);
            gxneed(f || q->vertex_props,"unknown vertex property %s",v->keys[j]);
            v->vals[j]=gbind(q,list_nth(kv,2*j+1));
            if(f && v->label && f->att==v->label->key && f->type==INT8OID)
                v->seek[0]=v->vals[j];
        }
    }
    if(v->slot<0){v->fresh=true;v->slot=gdeclare(q,a->name);}
}
static void gbpath(GQuery *q,GPath *p,cypher_path *a)
{
    cypher_node *start,*end;
    gxneed(is_ag_node(a,cypher_path) && a->path,"expected a path");
    p->n=list_length(a->path)/2;p->slot=-1;
    gxneed(p->n<=GX_MAX,"pattern too long");
    p->v=gxnew(GVertex,p->n+1);
    p->r=gxnew(GRel,p->n+1);
    start=linitial(a->path);end=llast(a->path);
    if(a->selector){
        gxneed(p->n==1,"shortest path requires one segment");
        p->shortest=true;
        p->all=gxstr(a->selector,"allshortestpaths");
        gop(q,p->all?"AllShortestPaths":"ShortestPath");
    }
    p->reverse=!p->shortest && !a->var_name && gslot(q,start->name)<0 && gslot(q,end->name)>=0;
    for(int i=0;i<=p->n;i++){
        int off=(p->reverse?p->n-i:i)*2;
        gbvertex(q,&p->v[i],list_nth(a->path,off));
        if(i<p->n){
            cypher_relationship *r=list_nth(a->path,off+(p->reverse?-1:1));
            GRel *b=&p->r[i];
            gxneed(is_ag_node(r,cypher_relationship) && !r->use_equals,"invalid edge");
            b->types=gxnew(GType *,q->ntypes+1);
            for(int k=0;k<list_length(r->types);k++){
                char *tag=strVal(list_nth(r->types,k));
                int before=b->n;
                for(int j=0;j<q->ntypes;j++){
                    if(gxstr(q->types[j].name,tag)){
                        for(int h=0;h<b->n;h++)
                            gxneed(b->types[h]!=&q->types[j],"duplicate relationship type");
                        b->types[b->n++]=&q->types[j];
                    }
                }
                gxneed(b->n>before,"unknown relationship %s",tag);
            }
            if(!r->types){
                for(int j=0;j<q->ntypes;j++){
                    bool dup=false;
                    for(int h=0;h<b->n;h++)
                        if(b->types[h]->kind==q->types[j].kind) dup=true;
                    if(!dup) b->types[b->n++]=q->types+j;
                }
                gxneed(b->n,"missing edge model");
            }
            b->dir=r->dir==0?2:((r->dir<0)^p->reverse);
            b->slot=-1;
            if(r->name){
                gxneed(gslot(q,r->name)<0 && !r->varlen,"duplicate or variable-length edge binding");
                b->slot=gdeclare(q,r->name);
            }
            if(r->props){
                List *kv;
                gxneed(!r->varlen && !p->shortest && is_ag_node(r->props,cypher_map),
                       "relationship map requires a fixed step");
                if(b->slot<0) b->slot=gallocslot(q);
                kv=((cypher_map *)r->props)->keyvals;
                b->predicate=gexpr(X_AND,list_length(kv)/2);
                for(int j=0;j<b->predicate->n;j++){
                    GExpr *eq=gexpr(X_OP,2),*field=gexpr(X_PROP,1);
                    eq->name="=";
                    field->name=strVal(list_nth(kv,j*2));
                    field->a[0]=gexpr(X_VAR,0);field->a[0]->slot=b->slot;
                    eq->a[0]=field;eq->a[1]=gbind(q,list_nth(kv,j*2+1));
                    b->predicate->a[j]=eq;
                }
            }
            b->lo=b->hi=1;
            if(r->varlen){
                A_Indices *aidx=(A_Indices *)r->varlen;
                gxneed(IsA(aidx,A_Indices),"invalid bounds");
                b->lo=bound_int(aidx->lidx);
                b->hi=aidx->uidx?bound_int(aidx->uidx):INT_MAX;
                gxneed(b->lo>=0 && b->hi>=b->lo,"invalid path range");
            }
        }
    }
    if(!p->shortest) gop(q,p->n?(p->reverse?"ReverseExpand":"GraphExpand"):"VertexScan");
    if(a->var_name){
        gxneed(gslot(q,a->var_name)<0,"duplicate path");
        p->slot=gdeclare(q,a->var_name);
    }
}
/* A search can be reused across endpoint pairs only for deterministic,
 * node-local tests. Keep the original WHERE to recheck the final witness.
 * Never move tests across OR, NOT, another MATCH or a WITH boundary. */
static bool
g_node_local(GExpr *e,int slot)
{
    if(!e || e->sub) return false;
    check_stack_depth();
    switch(e->op){
        case X_VAR: return e->slot==slot;
        case X_CONST: return true;
        case X_PROP: case X_NULL: case X_AND: case X_OR: case X_NOT: case X_OP:
            for(int i=0;i<e->n;i++)
                if(!g_node_local(e->a[i],slot)) return false;
            return true;
        default: return false;
    }
}

static void
g_shortest_filters(GQuery *q,GPath *p,GExpr *where)
{
    int n=where->op==X_AND?where->n:1;
    for(int i=0;i<n;i++){
        GExpr *e=where->op==X_AND?where->a[i]:where;
        GExpr *nodes;
        if(e->op!=X_QUANT || e->elem!=CPFK_ALL) continue;
        nodes=e->a[0];
        if(nodes->op!=X_CALL || !gxstr(nodes->name,"nodes") || nodes->n!=1 ||
           nodes->a[0]->op!=X_VAR || nodes->a[0]->slot!=p->slot ||
           !g_node_local(e->a[1],e->slot)) continue;
        if(!p->node_filters){
            p->node_filters=gxnew(GExpr *,n);
            gop(q,"ShortestNodeFilter");
        }
        p->node_filters[p->nfilters++]=e;
    }
}

static GMatch *gbmatch(GQuery *q,List *patterns,Node *where,bool optional)
{
    GMatch *m=gxnew(GMatch,1);
    GVertex *v;
    m->optional=optional;
    m->lo=q->nv;
    if(optional) gop(q,"Optional");
    m->n=list_length(patterns);
    gxneed(m->n && m->n<=GX_MAX,"invalid MATCH");
    m->p=gxnew(GPath,m->n);
    for(int i=0;i<m->n;i++){
        gbpath(q,m->p+i,list_nth(patterns,i));
        m->p[i].bound=q->nv;
    }
    m->hi=q->nv;
    m->where=gn_membership(gbind(q,where),m->lo);
    for(int j=0;j<m->n;j++) for(int k=0;k<m->p[j].n;k++){
        GExpr *pred=m->p[j].r[k].predicate;
        if(pred){
            if(m->where){
                GExpr *both=gexpr(X_AND,2);
                both->a[0]=pred;both->a[1]=m->where;m->where=both;
            }else m->where=pred;
        }
    }
    gn_pattern(q,m);
    if(m->where) for(int i=0;i<m->n;i++){
        GPath *p=&m->p[i];
        if(p->shortest && p->slot>=0) g_shortest_filters(q,p,m->where);
    }
    /* Push only independent conjuncts across an inner pattern boundary.
     * Keeping the original predicate preserves three-valued semantics. */
    if(m->n>1 && m->where && m->where->op==X_AND){
        GExpr *w=m->where;
        for(int j=0;j<w->n;j++){
            for(int i=0;i<m->n-1;i++){
                GPath *p=m->p+i;
                if(gexternal(w->a[j],p->bound)){
                    if(!p->early){
                        p->early=gexpr(X_AND,w->n);
                        p->early->n=0;
                        gop(q,"EarlyFilter");
                    }
                    p->early->a[p->early->n++]=w->a[j];
                    break;
                }
            }
        }
    }
    /* A small, already bound endpoint set can replace an unkeyed label
     * scan. Retain the original IN recheck and both label predicates. */
    for(int i=0;i<m->n;i++){
        GPath *p=m->p+i;
        GVertex *end=p->v+p->n;
        if(p->n && end->fresh && !end->seek[0] && !p->shortest)
            end->seek[0]=gprobe(q,end,m->where,m->lo);
    }
    if(pgadj_frontier_paths && m->n==1 && m->where && !optional)
    for(int i=0;i<(m->where->op==X_AND?m->where->n:1);i++){
        GPath *p=m->p;
        GExpr *term=m->where->op==X_AND?m->where->a[i]:m->where;
        GExpr *lhs,*rhs; GVertex *a;
        if(term->op!=X_OP || !gxstr(term->name,"IN")) continue;
        lhs=term->a[0];rhs=term->a[1];
        a=p->v;
        if(p->n==1 && !p->shortest && p->slot<0 && p->r->lo==1 && p->r->hi==1 &&
           a->fresh && a->label && !a->n && a[1].fresh && !a[1].n &&
           lhs->op==X_VAR && lhs->slot==a[1].slot && rhs->op==X_LIST && rhs->n<=8){
            bool safe=true;
            for(int j=0;j<rhs->n;j++)
                if(rhs->a[j]->op!=X_VAR || rhs->a[j]->slot>=m->lo) safe=false;
            if(safe){
                GVertex tmp=a[0];
                a[0]=a[1];a[1]=tmp;
                a[0].anchors=rhs;
                if(p->r->dir!=2) p->r->dir=1-p->r->dir;
                gop(q,"BoundSetScan");break;
            }
        }
    }
    v=m->p[0].v;
    if(m->where && v->fresh && !v->seek[0] && !v->anchors){
        GExpr *w=m->where;
        if(w->op==X_OR && w->n==2){
            GExpr *a=gprobe(q,v,w->a[0],m->lo),*b=gprobe(q,v,w->a[1],m->lo);
            if(a && b){v->seek[0]=a;v->seek[1]=b;gop(q,"UnionSeek");}
        }else v->seek[0]=gprobe(q,v,w,m->lo);
    }
    gn_text(q,v,m->where);
    return m;
}
static int gaggregate(GExpr *x)
{
    if(x->op!=X_CALL) return AG_NONE;
    if(gxstr(x->name,"count")) return AG_COUNT;
    if(gxstr(x->name,"collect")) return AG_COLLECT;
    if(gxstr(x->name,"sum")) return AG_SUM;
    if(gxstr(x->name,"min")) return AG_MIN;
    if(gxstr(x->name,"avg")) return AG_AVG;
    if(gxstr(x->name,"max")) return AG_MAX;
    if(gxstr(x->name,"head") && x->n==1 && gaggregate(x->a[0])==AG_COLLECT) return AG_HEAD;
    return AG_NONE;
}
/* Split aggregate leaves from the scalar expression that consumes them.
 * Hidden accumulators never become visible in the following WITH scope. */
static bool gn_hasagg(GExpr *x)
{
    if(!x) return false;
    if(gaggregate(x)) return true;
    for(int i=0;i<x->n;i++) if(gn_hasagg(x->a[i])) return true;
    return false;
}
static void gn_checkagg(GExpr *x)
{
    for(int i=0;i<x->n;i++) gxneed(!gn_hasagg(x->a[i]),"nested aggregate");
}
static GExpr *gn_lift(GQuery *q,GStage *s,GExpr *x,Bitmapset *locals)
{
    int agg;
    if(!x) return NULL;
    agg=gaggregate(x);
    if(agg){
        GColumn *c;
        GExpr *v=gexpr(X_VAR,0);
        gxneed(s->n<GX_MAX,"too many aggregate slots");
        c=s->cols+s->n++;
        c->agg=agg;c->expr=agg==AG_HEAD?x->a[0]:x;
        gn_checkagg(c->expr);
        c->slot=v->slot=gallocslot(q);
        return v;
    }
    gxneed((x->op!=X_VAR || bms_is_member(x->slot,locals)) && !x->sub,
           "ungrouped expression outside aggregate");
    for(int i=0;i<x->n;i++){
        Bitmapset *nested=locals;
        if((x->op==X_QUANT || x->op==X_COMP) && i>0)
            nested=bms_add_member(bms_copy(locals),x->slot);
        x->a[i]=gn_lift(q,s,x->a[i],nested);
    }
    return x;
}
static bool gn_same(GExpr *a,GExpr *b)
{
    if(a==b) return true;
    if(!a || !b || a->op!=b->op || a->n!=b->n) return false;
    if(a->op==X_VAR) return a->slot==b->slot;
    if(a->op==X_CONST) return a->constant.tag==b->constant.tag && !gcmp(a->constant,b->constant);
    if((a->op!=X_PROP && a->op!=X_CALL && a->op!=X_OP) ||
       a->elem!=b->elem || !gxstr(a->name,b->name) || a->distinct!=b->distinct || a->star!=b->star) return false;
    for(int i=0;i<a->n;i++) if(!gn_same(a->a[i],b->a[i])) return false;
    return true;
}
static GExpr *gn_order(GStage *s,GExpr *x)
{
    if(!x) return x;
    for(int i=0;i<s->nout;i++) if(gn_same(s->cols[i].expr,x)){
        GExpr *a=gexpr(X_VAR,0);a->slot=s->cols[i].slot;return a;
    }
    gxneed(x->op!=X_VAR || x->slot>=s->cols[0].slot,"unprojected ORDER BY variable after aggregation or DISTINCT");
    for(int i=0;i<x->n;i++) x->a[i]=gn_order(s,x->a[i]);
    return x;
}
static GStage *gbstage(GQuery *q,List *clauses,int *at)
{
    GStage *s=gxnew(GStage,1);
    Node *a=NULL,*skip=NULL,*limit=NULL,*filter=NULL;
    List *items=NIL,*order=NIL;
    int old;
    s->m=gxnew(GMatch *,list_length(clauses));
    while(*at<list_length(clauses)-1){
        a=list_nth(clauses,(*at)++);
        if(is_ag_node(a,cypher_match)){
            cypher_match *m=(cypher_match *)a;
            s->m[s->nm++]=gbmatch(q,m->pattern,m->where,m->optional);
        }else if(is_ag_node(a,cypher_unwind)){
            ResTarget *r=((cypher_unwind *)a)->target;
            GMatch *m=gxnew(GMatch,1);
            m->unwind=gbind(q,r->val); m->lo=gdeclare(q,r->name);
            s->m[s->nm++]=m;gop(q,"Unwind");
        }else if(is_ag_node(a,cypher_with)){
            cypher_with *w=(cypher_with *)a;
            skip=w->skip;
            items=w->items;order=w->order_by;limit=w->limit;filter=w->where;
            s->distinct=w->distinct;
            break;
        }else if(is_ag_node(a,cypher_return)){
            cypher_return *r=(cypher_return *)a;
            skip=r->skip;
            gxneed(r->op==SETOP_NONE && *at==list_length(clauses)-1,"invalid RETURN");
            items=r->items;order=r->order_by;limit=r->limit;s->distinct=r->distinct;
            break;
        }else invalid("pgadj: read clauses only");
    }
    /* Expand a star without modifying a cached syntax tree. */
    {
        List *expanded=NIL;
        ListCell *lc;
        foreach(lc,items){
            ResTarget *t=lfirst(lc);
            if(IsA(t->val,ColumnRef) && list_length(((ColumnRef *)t->val)->fields)==1 &&
               IsA(linitial(((ColumnRef *)t->val)->fields),A_Star)){
                int order[GX_SLOTS];
                for(int i=0;i<q->ns;i++){
                    int j=i;
                    while(j>0 && strcmp(q->scope[order[j-1]].name,q->scope[i].name)>0){
                        order[j]=order[j-1];j--;
                    }
                    order[j]=i;
                }
                for(int i=0;i<q->ns;i++){
                    ResTarget *r=makeNode(ResTarget);
                    ColumnRef *ref=makeNode(ColumnRef);
                    ref->fields=list_make1(makeString(q->scope[order[i]].name));
                    r->val=(Node *)ref;
                    expanded=lappend(expanded,r);
                }
            }else expanded=lappend(expanded,t);
        }
        items=expanded;
    }
    s->n=list_length(items);s->nsort=list_length(order);
    gxneed(s->n>0 && s->n<=GX_MAX && s->nsort<=GX_MAX,"invalid projection");
    s->nout=s->n;s->cols=gxnew(GColumn,GX_MAX);
    old=q->ns;
    for(int i=0;i<s->n;i++){
        ResTarget *t=list_nth(items,i);
        GColumn *c=&s->cols[i];
        c->name=t->name?t->name:IsA(t->val,ColumnRef)?variable(t->val):psprintf("_col%d",i);
        for(int j=0;j<i;j++) gxneed(!gxstr(c->name,s->cols[j].name),"duplicate alias %s",c->name);
        c->expr=gbind(q,t->val);
        c->agg=gaggregate(c->expr);
        if(c->agg){
            if(c->agg==AG_HEAD) c->expr=c->expr->a[0];
            gn_checkagg(c->expr);
            gxneed(c->expr->n==1 || (c->expr->star && c->agg==AG_COUNT),"invalid aggregate");
            s->aggregate=true;
        }
    }
    for(int i=0;i<s->n;i++) s->cols[i].slot=gdeclare(q,s->cols[i].name);
    for(int i=0;i<s->nout;i++){
        GColumn *c=s->cols+i;
        if(!c->agg && gn_hasagg(c->expr)){
            c->expr=gn_lift(q,s,c->expr,NULL);c->agg=AG_DERIVED;
            s->aggregate=true;
        }
    }
    s->sort=gxnew(GExpr *,s->nsort+1);s->dir=gxnew(int,s->nsort+1);
    for(int i=0;i<s->nsort;i++){
        SortBy *sort=list_nth(order,i);
        s->sort[i]=gbind(q,sort->node);
        if(s->aggregate || s->distinct) s->sort[i]=gn_order(s,s->sort[i]);
        s->dir[i]=sort->sortby_dir==SORTBY_DESC?-1:1;
    }
    if(!s->aggregate && !s->distinct) s->where=gbind(q,filter);
    memmove(q->scope,q->scope+old,s->nout*sizeof(GSymbol));
    q->ns=s->nout;
    if(s->aggregate || s->distinct) s->where=gbind(q,filter);
    s->limit=-1;
    if(skip){
        GExpr *x=gbind(q,skip);
        gxneed(x->op==X_CONST && x->constant.tag==GINT && x->constant.i>=0 &&
               x->constant.i<INT_MAX,"invalid SKIP");
        s->skip=x->constant.i;
        gop(q,"Skip");
    }
    if(limit){
        GExpr *x=gbind(q,limit);
        gxneed(x->op==X_CONST && x->constant.tag==GINT && x->constant.i>=0 &&
               x->constant.i<INT_MAX-s->skip,"invalid LIMIT");
        s->limit=x->constant.i?x->constant.i+s->skip:0;
    }
    if(!s->aggregate && !s->distinct && !s->where && s->limit>0 && s->nsort){
        GExpr *first=s->sort[0];
        if(pgadj_frontier_paths && first->op==X_PROP && gexternal(first,s->cols[0].slot))
            s->leading=first;
        if(first->op==X_VAR){
            for(int i=0;i<s->n;i++)
                if(first->slot==s->cols[i].slot && (s->cols[i].expr->op==X_PROP ||
                   (pgadj_frontier_paths && s->cols[i].expr->op==X_VAR)))
                    s->leading=s->cols[i].expr;
        }
    }
    if(s->aggregate) gop(q,"Group");
    if(s->distinct) gop(q,"Distinct");
    gop(q,s->nsort?(limit?"TopK":"Sort"):"Project");
    return s;
}
