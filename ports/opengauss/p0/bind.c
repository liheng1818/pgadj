/* Bind a typed subset of the shared PostgreSQL Cypher AST. Never dispatch
 * on query strings, parameter names, aliases or benchmark operation names. */
#include "postgres.h"
#include "nodes/cypher_nodes.h"
#include "plan.h"

extern List *og_parse(const char *);
extern void og_parse_error(const char *) __attribute__((noreturn));
#define need(cond, why) do { if (!(cond)) og_parse_error(why); } while (0)
static bool eq(const char *a,const char *b) { return a && b && !strcmp(a,b); }
typedef struct {
    const Mapping *map;
    GraphPlan *p;
    const char *source, *peer, *edge, *old;
    Field saved;
    bool pair, with, returned, assigned;
} Scope;

static const char *name_of(Node *n) {
    need(n && IsA(n,ColumnRef),"expected variable");
    List *fields=((ColumnRef *)n)->fields;
    need(list_length(fields)==1 && IsA(linitial(fields),String),"invalid variable");
    return strVal(linitial(fields));
}
static Field property(Scope *s,Node *n) {
    need(n && IsA(n,A_Indirection),"expected a property");
    A_Indirection *ind=(A_Indirection *)n;
    const char *v=name_of(ind->arg);
    need(list_length(ind->indirection)==1 && IsA(linitial(ind->indirection),String),"invalid property");
    const char *key=strVal(linitial(ind->indirection));
    if (eq(s->source,v) && eq(key,"kid")) return SOURCE_KEY;
    if (eq(s->source,v) && eq(key,"ts")) return SOURCE_TS;
    if (eq(s->peer,v) && eq(key,"kid")) return PEER_KEY;
    if (eq(s->edge,v) && eq(key,"ts")) return REL_TS;
    if (!s->map->physical_edges && eq(s->edge,v) && eq(key,"eid")) return REL_ID;
    og_parse_error("unbound variable or unmapped property");
}
static Input value(Node *n) {
    Input v={.set=1};
    need(n,"missing value");
    bool minus=false;
    if (IsA(n,A_Expr)) {
        A_Expr *op=(A_Expr *)n;
        A_Const *zero=(A_Const *)op->lexpr;
        need(list_length(op->name)==1 && eq(strVal(linitial(op->name)),"-") &&
             zero && IsA(zero,A_Const) && IsA(&zero->val,Integer) &&
             intVal(&zero->val)==0 && op->rexpr && IsA(op->rexpr,A_Const),"expected numeric literal");
        n=op->rexpr;
        minus=true;
    }
    if (is_ag_node(n,cypher_param)) v.param=((cypher_param *)n)->name;
    else if (IsA(n,A_Const) && !((A_Const *)n)->isnull && IsA(&((A_Const *)n)->val,Integer))
        v.literal=intVal(&((A_Const *)n)->val);
    else if (is_ag_node(n,cypher_integer_const)) v.literal=((cypher_integer_const *)n)->integer;
    else if (IsA(n,A_Const) && IsA(&((A_Const *)n)->val,Float)) {
        const char *digits=((A_Const *)n)->val.fval.fval;
        char *end;
        errno=0;
        unsigned long long magnitude=strtoull(digits,&end,10);
        need(!errno && end!=digits && !*end && magnitude<=(uint64_t)INT64_MAX+minus,
             "expected a bigint literal");
        if (magnitude>(uint64_t)INT64_MAX) { v.literal=INT64_MIN; return v; }
        v.literal=(int64_t)magnitude;
    } else og_parse_error("expected an integer literal or a parameter");
    if (minus) v.literal=-v.literal;
    return v;
}
static void props(Scope *s,Node *n,Input *key,bool creating,bool rel) {
    if (!n) return;
    need(is_ag_node(n,cypher_map),"expected property map");
    List *pairs=((cypher_map *)n)->keyvals;
    for (int i=0;i<list_length(pairs);i+=2) {
        const char *name=strVal(list_nth(pairs,i));
        Input *dest=NULL;
        if (!rel && eq(name,"kid")) dest=key;
        if (creating && eq(name,"ts")) dest=&s->p->value;
        if (!s->map->physical_edges && rel && creating && eq(name,"eid")) dest=&s->p->eid;
        need(dest && !dest->set,"unsupported or repeated property");
        *dest=value(list_nth(pairs,i+1));
    }
}
static void vertex(Scope *s,Node *node,bool peer,bool creating) {
    need(is_ag_node(node,cypher_node),"expected vertex");
    cypher_node *v=(cypher_node *)node;
    need(!v->second_label && !v->use_equals &&
         (!v->label || eq(v->label,s->map->vertex)),"unmapped vertex label");
    need(!peer || !eq(v->name,s->source),"repeated endpoint variable");
    if (peer) s->peer=v->name;
    else s->source=v->name;
    props(s,v->props,peer ? &s->p->peer : &s->p->key,creating,false);
}
static void predicate(Scope *s,Node *n) {
    if (!n) return;
    if (IsA(n,BoolExpr) && ((BoolExpr *)n)->boolop==AND_EXPR) {
        ListCell *c;
        foreach(c,((BoolExpr *)n)->args) predicate(s,lfirst(c));
        return;
    }
    need(is_ag_node(n,cypher_comparison_aexpr),"expected a key equality");
    cypher_comparison_aexpr *e=(cypher_comparison_aexpr *)n;
    need(list_length(e->name)==1,"expected a binary predicate");
    const char *op=strVal(linitial(e->name));
    Field f=property(s,e->lexpr);
    Input *key=f==SOURCE_KEY ? &s->p->key : f==PEER_KEY ? &s->p->peer : NULL;
    if (key) {
        need(eq(op,"=") && !key->set,"invalid or duplicate key equality");
        *key=value(e->rexpr);
        return;
    }
    need(!s->p->filter.set,"only one numeric property filter is supported");
    s->p->tested=f;
    s->p->filter=value(e->rexpr);
    s->p->compare=eq(op,"<") ? 1 : eq(op,"=") ? 2 : eq(op,"<=") ? 3 :
                  eq(op,">") ? 4 : eq(op,"<>") ? 5 : eq(op,">=") ? 6 : 0;
    need(s->p->compare,"unknown comparison");
}
static void pattern(Scope *s,Node *node,bool create,bool merge) {
    GraphPlan *p=s->p;
    need(is_ag_node(node,cypher_path),"expected path");
    cypher_path *path=(cypher_path *)node;
    List *parts=path->path;
    need(!path->selector && !path->var_name,"named or selected path");
    if (list_length(parts)==1) {
        need(!merge && !p->expand && !s->pair && !(create && s->source),"invalid vertex clause");
        s->pair=s->source!=NULL;
        vertex(s,linitial(parts),s->pair,create);
        need(s->source && (!s->pair || s->peer),"name the matched vertices");
        if (create) p->action=NEW_NODE;
        return;
    }
    need(list_length(parts)==3 && !p->expand && is_ag_node(lsecond(parts),cypher_relationship),
         "expected a directed one-hop relationship");
    cypher_relationship *r=lsecond(parts);
    need(!r->varlen && !r->use_equals && r->dir!=CYPHER_REL_DIR_NONE &&
         list_length(r->types)==1 && eq(r->label,s->map->relation),"unmapped relationship or direction");
    p->reverse=r->dir==CYPHER_REL_DIR_LEFT;
    if (create) {
        cypher_node *a=linitial(parts), *b=llast(parts);
        need(s->pair && !a->props && !b->props && !a->label && !b->label &&
             ((eq(a->name,s->source) && eq(b->name,s->peer)) ||
              (eq(a->name,s->peer) && eq(b->name,s->source))),"bind both endpoints before CREATE/MERGE");
        p->reverse^=eq(a->name,s->peer);
        p->action=merge ? MERGE_EDGE : NEW_EDGE;
    } else {
        need(!s->source,"unexpected second path");
        vertex(s,linitial(parts),false,false);
        vertex(s,llast(parts),true,false);
        need(s->source,"name the starting vertex");
    }
    need(!eq(s->source,r->name) && !eq(s->peer,r->name),"relationship variable shadows vertex");
    p->expand=1;
    s->edge=r->name;
    props(s,r->props,NULL,create && !merge,true);
}
static void assign(Scope *s,cypher_set *set) {
    GraphPlan *p=s->p;
    need(!s->assigned && !set->is_remove && list_length(set->items)==1,"expected one SET");
    cypher_set_item *it=linitial(set->items);
    need(!it->is_add && property(s,it->prop)==(p->expand ? REL_TS : SOURCE_TS),
         "only ts is mutable");
    if (p->action==READ_GRAPH) p->action=p->expand ? CHANGE_EDGE : CHANGE_NODE;
    p->value=value(it->expr);
    s->assigned=true;
}
static void remember(Scope *s,cypher_with *w) {
    need(!w->distinct && !w->order_by && !w->skip && !w->limit && !w->where &&
         list_length(w->items)==2,"expected WITH entity, property AS alias");
    ResTarget *a=linitial(w->items), *b=lsecond(w->items);
    const char *entity=s->p->expand ? s->edge : s->source;
    need(!a->name && eq(name_of(a->val),entity) && b->name && !eq(b->name,entity),"invalid WITH binding");
    s->old=b->name;
    s->saved=property(s,b->val);
    s->with=true;
}
static void project(Scope *s,cypher_return *ret) {
    GraphPlan *p=s->p;
    const char *aliases[MAX_OUTPUTS]={0};
    need(!ret->distinct && !ret->skip && !ret->op && list_length(ret->items)>0 &&
         list_length(ret->items)<=MAX_OUTPUTS,"unsupported projection");
    ListCell *c;
    foreach(c,ret->items) {
        ResTarget *r=lfirst(c);
        Field f;
        if (s->with) {
            need(eq(name_of(r->val),s->old),"expected saved WITH alias");
            f=s->saved;
        } else if (IsA(r->val,FuncCall)) {
            FuncCall *fn=(FuncCall *)r->val;
            need(p->expand && p->action==READ_GRAPH && list_length(ret->items)==1 &&
                 list_length(fn->funcname)==1 && !pg_strcasecmp(strVal(linitial(fn->funcname)),"count") &&
                 !fn->agg_distinct && !fn->agg_filter && !fn->over && !fn->agg_order &&
                 (fn->agg_star || (list_length(fn->args)==1 && eq(name_of(linitial(fn->args)),s->edge))),
                 "expected count(relationship)");
            f=DEGREE;
        } else f=property(s,r->val);
        for (int j=0;j<p->ncols;j++) need(!eq(r->name,aliases[j]),"duplicate alias");
        aliases[p->ncols]=r->name;
        p->out[p->ncols++]=f;
    }
    foreach(c,ret->order_by) {
        SortBy *by=lfirst(c);
        need(p->nsort<MAX_OUTPUTS && by->sortby_nulls==SORTBY_NULLS_DEFAULT &&
             by->sortby_dir!=SORTBY_USING,"unsupported ordering");
        bool alias=IsA(by->node,ColumnRef);
        int i=0;
        for (;i<p->ncols;i++)
            if (alias ? eq(name_of(by->node),aliases[i]) : property(s,by->node)==p->out[i]) break;
        need(i<p->ncols,"ORDER BY requires a projected expression");
        p->order[p->nsort++]=(i+1)*(by->sortby_dir==SORTBY_DESC ? -1 : 1);
    }
    if (ret->limit) p->limit=value(ret->limit);
    s->returned=true;
}
void og_bind(const char *query,const Mapping *catalog,GraphPlan *p) {
    List *ast=og_parse(query);
    memset(p,0,sizeof(*p));
    p->physical_edges=catalog->physical_edges;
    Scope s={.map=catalog,.p=p};
    for (int i=0;i<list_length(ast)-1;i++) {
        Node *n=list_nth(ast,i);
        need(n && !s.returned,"unexpected clause after RETURN");
        if (is_ag_node(n,cypher_return)) {
            need(!s.with || p->action==DROP_EDGE || p->action==DROP_NODE,"expected DELETE after WITH");
            project(&s,(cypher_return *)n);
        } else if (is_ag_node(n,cypher_set) && !s.with) assign(&s,(cypher_set *)n);
        else {
            need(p->action==READ_GRAPH && (!s.with || is_ag_node(n,cypher_delete)),"unexpected write clause");
            if (is_ag_node(n,cypher_match)) {
                cypher_match *m=(cypher_match *)n;
                need(!m->optional,"OPTIONAL MATCH not supported");
                ListCell *c;
                foreach(c,m->pattern) pattern(&s,lfirst(c),false,false);
                predicate(&s,m->where);
            } else if (is_ag_node(n,cypher_create)) {
                List *paths=((cypher_create *)n)->pattern;
                need(list_length(paths)==1,"expected one CREATE path");
                pattern(&s,linitial(paths),true,false);
            } else if (is_ag_node(n,cypher_merge)) {
                cypher_merge *m=(cypher_merge *)n;
                need(!m->on_match && !m->on_create,"conditional MERGE not supported");
                pattern(&s,m->path,true,true);
            } else if (is_ag_node(n,cypher_with)) remember(&s,(cypher_with *)n);
            else if (is_ag_node(n,cypher_delete)) {
                cypher_delete *d=(cypher_delete *)n;
                need(list_length(d->exprs)==1 && eq(name_of(linitial(d->exprs)),p->expand?s.edge:s.source),
                     "unbound DELETE target");
                p->action=p->expand ? DROP_EDGE : DROP_NODE;
                p->detach=d->detach;
            } else og_parse_error("unsupported clause");
        }
    }
    need(p->key.set && (!s.pair || (p->expand && p->peer.set)),"missing vertex kid");
    need(!p->filter.set || p->action==READ_GRAPH,"property comparisons are read-only");
    need(p->action!=READ_GRAPH || p->ncols,"read requires RETURN");
    need(!p->expand || p->action==READ_GRAPH || p->peer.set,"edge write needs both keys");
    need((p->action!=DROP_NODE && p->action!=DROP_EDGE) || s.with || !p->ncols,
         "project deleted properties with WITH before DELETE");
}
