/* Bind a typed subset of the shared PostgreSQL Cypher AST. Never dispatch
 * on query strings, parameter names, aliases or benchmark operation names. */
#include "postgres.h"
#include "nodes/cypher_nodes.h"
#include "plan.h"

extern List *og_parse(const char *);
extern void og_parse_error(const char *) __attribute__((noreturn));
#define need(cond, why) do { if (!(cond)) og_parse_error(why); } while (0)
#include "labels.h"
static bool eq(const char *a,const char *b) { return a && b && !strcmp(a,b); }
typedef struct {
    const Mapping *map;
    LabelSyntax *labels;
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
static Field column(Scope *s,Owner owner,const char *key) {
    GraphPlan *p=s->p;
    if (owner==SRC && eq(key,"kid")) return SOURCE_KEY;
    if (owner==SRC && eq(key,"ts")) return SOURCE_TS;
    if (owner==DST && eq(key,"kid")) return PEER_KEY;
    if (owner==REL && eq(key,"ts")) return REL_TS;
    if (!p->physical_edges && owner==REL && eq(key,"eid")) return REL_ID;
    need(p->physical_edges && !eq(key,"eid") && !eq(key,"x1ref") &&
         !eq(key,"src") && !eq(key,"dst") && !eq(key,"rel_type") && !eq(key,"labels"),
         "unmapped property");
    p->native=1;
    for (int i=0;i<p->nprops;i++)
        if (p->props[i].owner==owner && eq(p->props[i].name,key)) return EXTRA+i;
    need(p->nprops<MAX_PROPS,"too many properties");
    p->props[p->nprops]=(Property){owner,key};
    return EXTRA+p->nprops++;
}
static Owner owner_of(Scope *s,const char *v) {
    if (eq(s->source,v)) return SRC;
    if (eq(s->peer,v)) return DST;
    if (eq(s->edge,v)) return REL;
    og_parse_error("unbound variable");
}
static Field property(Scope *s,Node *n) {
    need(n && IsA(n,A_Indirection),"expected a property");
    A_Indirection *ind=(A_Indirection *)n;
    const char *v=name_of(ind->arg);
    need(list_length(ind->indirection)==1 && IsA(linitial(ind->indirection),String),"invalid property");
    const char *key=strVal(linitial(ind->indirection));
    return column(s,owner_of(s,v),key);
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
static Input typed_value(Node *n) {
    if (n && is_ag_node(n,cypher_bool_const))
        return (Input){.set=1,.text=((cypher_bool_const *)n)->boolean ? "true" : "false"};
    if (n && IsA(n,A_Const)) {
        A_Const *a=(A_Const *)n;
        Input v={.set=1};
        if (a->isnull) v.null_value=1;
        else if (IsA(&a->val,String)) v.text=strVal(&a->val);
        else if (IsA(&a->val,Boolean)) v.text=a->val.boolval.boolval ? "true" : "false";
        else if (IsA(&a->val,Float)) v.text=a->val.fval.fval;
        else return value(n);
        return v;
    }
    if (n && IsA(n,A_Expr)) {
        A_Expr *op=(A_Expr *)n;
        A_Const *a=(A_Const *)op->rexpr,*z=(A_Const *)op->lexpr;
        if (a && IsA(a,A_Const) && IsA(&a->val,Float) && z && IsA(z,A_Const) &&
            IsA(&z->val,Integer) && !intVal(&z->val) && eq(strVal(linitial(op->name)),"-")) {
            char *digits=a->val.fval.fval;
            char *str=palloc(strlen(digits)+2);
            str[0]='-';
            strcpy(str+1,digits);
            return (Input){.set=1,.text=str};
        }
    }
    return value(n);
}
static void set_property(GraphPlan *p,Field f,Node *n) {
    need(f==REL_TS || f==SOURCE_TS || f>=EXTRA,"immutable key");
    need(p->nwrites<MAX_PROPS,"too many properties");
    for (int i=0;i<p->nwrites;i++) need(p->writes[i].field!=f,"duplicate assignment");
    Input in=p->physical_edges ? typed_value(n) : value(n);
    if (f==REL_TS || f==SOURCE_TS) {
        if (in.null_value || in.text) p->native=1;
        p->value=in;
    }
    p->writes[p->nwrites++]=(Binding){f,in,0};
}
static void condition(GraphPlan *p,Field f,Node *n,int cmp) {
    need(p->ntests<MAX_PROPS && cmp,"invalid comparison");
    p->native=1;
    p->tests[p->ntests++]=(Binding){f,typed_value(n),cmp};
}
static void props(Scope *s,Node *n,Input *key,bool creating,bool rel) {
    if (!n) return;
    need(is_ag_node(n,cypher_map),"expected property map");
    GraphPlan *p=s->p;
    List *pairs=((cypher_map *)n)->keyvals;
    for (int i=0;i<list_length(pairs);i+=2) {
        const char *name=strVal(list_nth(pairs,i));
        Node *expr=list_nth(pairs,i+1);
        if (!rel && eq(name,"kid")) {
            need(!key->set,"duplicate kid");
            *key=value(expr);
        } else if (rel && !p->physical_edges && creating && eq(name,"eid")) {
            need(!p->eid.set,"duplicate eid");
            p->eid=value(expr);
        } else {
            Owner o=rel ? REL : key==&p->key ? SRC : DST;
            Field f=column(s,o,name);
            if (creating) set_property(p,f,expr);
            else {
                need(p->physical_edges,"unsupported or repeated property");
                condition(p,f,expr,2);
            }
        }
    }
}
static void vertex(Scope *s,Node *node,bool peer,bool creating) {
    need(is_ag_node(node,cypher_node),"expected vertex");
    cypher_node *v=(cypher_node *)node;
    need(!v->use_equals,"unsupported vertex syntax");
    const char *labels[MAX_LABELS]={v->label,v->second_label};
    for (int i=0;i<s->labels->nodes;i++) {
        LabelList *extra=&s->labels->extra[i];
        if (extra->location==v->location)
            for (int j=0;j<extra->count;j++) labels[j+2]=extra->names[j];
    }
    for (int j=0;j<MAX_LABELS;j++) {
        if (!labels[j] || eq(labels[j],s->map->vertex)) continue;
        need(s->p->physical_edges,"unmapped vertex label");
        for (int i=0;i<j;i++) need(!eq(labels[i],labels[j]),"duplicate label");
        s->p->labels[peer][s->p->nlabels[peer]++]=labels[j];
        s->p->native=1;
    }
    need(!peer || !eq(v->name,s->source),"repeated endpoint variable");
    if (peer) s->peer=v->name;
    else s->source=v->name;
    if (!peer && !v->name && s->p->physical_edges) s->source="";
    props(s,v->props,peer ? &s->p->peer : &s->p->key,creating,false);
}
static void predicate(Scope *s,Node *n) {
    if (!n) return;
    if (IsA(n,BoolExpr) && ((BoolExpr *)n)->boolop==AND_EXPR) {
        ListCell *c;
        foreach(c,((BoolExpr *)n)->args) predicate(s,lfirst(c));
        return;
    }
    if (s->p->physical_edges && IsA(n,NullTest)) {
        NullTest *test=(NullTest *)n;
        need(s->p->ntests<MAX_PROPS,"too many conditions");
        s->p->native=1;
        s->p->tests[s->p->ntests++]=(Binding){property(s,(Node*)test->arg),{0},
                                             test->nulltesttype==IS_NULL ? 7 : 8};
        return;
    }
    need(is_ag_node(n,cypher_comparison_aexpr),"expected a key equality");
    cypher_comparison_aexpr *e=(cypher_comparison_aexpr *)n;
    need(list_length(e->name)==1,"expected a binary predicate");
    const char *op=strVal(linitial(e->name));
    Field f=property(s,e->lexpr);
    Input *key=f==SOURCE_KEY ? &s->p->key : f==PEER_KEY ? &s->p->peer : NULL;
    if (key && (eq(op,"=") || !s->p->physical_edges)) {
        need(eq(op,"=") && !key->set,"invalid or duplicate key equality");
        *key=value(e->rexpr);
        return;
    }
    int cmp=eq(op,"<") ? 1 : eq(op,"=") ? 2 : eq(op,"<=") ? 3 :
            eq(op,">") ? 4 : eq(op,"<>") ? 5 : eq(op,">=") ? 6 : 0;
    if (s->p->physical_edges) condition(s->p,f,e->rexpr,cmp);
    else {
        need(cmp && !s->p->filter.set,"expected one numeric comparison");
        s->p->tested=f;
        s->p->filter=value(e->rexpr);
        s->p->compare=cmp;
    }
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
    need(!r->varlen && !r->use_equals && r->dir!=CYPHER_REL_DIR_NONE,"expected directed relationship");
    need(list_length(r->types)<=MAX_TYPES,"too many relationship types");
    ListCell *type;
    foreach(type,r->types) p->types[p->ntypes++]=strVal(lfirst(type));
    if (p->ntypes!=1 || !eq(r->label,s->map->relation)) {
        need(p->physical_edges,"unmapped relationship or direction");
        p->native=1;
    }
    need(!merge || !r->props || p->physical_edges,"MERGE by properties requires EdgeRef");
    p->reverse=r->dir==CYPHER_REL_DIR_LEFT;
    if (create) {
        cypher_node *a=linitial(parts), *b=llast(parts);
        need(!a->props && !b->props && !a->label && !b->label,"unexpected endpoint properties");
        if (!merge && p->physical_edges && !s->source && !a->name && !b->name) {
            // Two distinct new vertices, even though neither has a name.
            s->source=s->peer="";
            p->native=p->create_pair=1;
        } else {
            need(s->pair && ((eq(a->name,s->source) && eq(b->name,s->peer)) ||
                             (eq(a->name,s->peer) && eq(b->name,s->source))),
                 "bind both endpoints before CREATE/MERGE");
            p->reverse^=eq(a->name,s->peer);
        }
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
    props(s,r->props,NULL,create,true);
    if (merge && r->props) {
        need(p->ntests+p->nwrites<=MAX_PROPS,"too many MERGE predicates");
        p->native=1;
        p->merge_keys=p->nwrites;
        for (int i=0;i<p->merge_keys;i++) {
            Binding key=p->writes[i];
            key.compare=2;
            p->tests[p->ntests++]=key;
        }
    }
}
static void assign(Scope *s,cypher_set *set) {
    GraphPlan *p=s->p;
    need(!s->assigned && (p->physical_edges || (!set->is_remove && list_length(set->items)==1)),
         "invalid SET");
    if (p->action==READ_GRAPH) p->action=p->expand ? CHANGE_EDGE : CHANGE_NODE;
    need(p->action==NEW_NODE || p->action==NEW_EDGE || p->action==CHANGE_NODE ||
         p->action==CHANGE_EDGE || p->action==MERGE_EDGE,"invalid SET target");
    ListCell *item;
    foreach(item,set->items) {
        cypher_set_item *it=lfirst(item);
        Field f=property(s,it->prop);
        need(!it->is_add && (f>=EXTRA ? p->props[f-EXTRA].owner==(p->expand ? REL : SRC)
                            : f==(p->expand ? REL_TS : SOURCE_TS)),"invalid SET target");
        set_property(p,f,it->expr);
    }
    s->assigned=true;
}
static void remember(Scope *s,cypher_with *w) {
    // Identity projection preserves the current binding. A predicate here
    // applies before RETURN, including any following LIMIT.
    if (s->p->physical_edges && !s->p->expand && list_length(w->items)==(s->pair ? 2 : 1)) {
        ResTarget *a=linitial(w->items);
        need(!w->distinct && !w->order_by && !w->skip && !w->limit && !a->name,
             "invalid WITH binding");
        const char *first=name_of(a->val);
        if (s->pair) {
            ResTarget *b=lsecond(w->items);
            const char *second=name_of(b->val);
            need(!b->name && ((eq(first,s->source) && eq(second,s->peer)) ||
                              (eq(second,s->source) && eq(first,s->peer))),"invalid WITH pair");
        } else need(eq(first,s->source),"invalid WITH variable");
        predicate(s,w->where);
        return;
    }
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
            const char *fnname=list_length(fn->funcname)==1 ? strVal(linitial(fn->funcname)) : NULL;
            if (p->physical_edges && fnname && (!pg_strcasecmp(fnname,"labels") ||
                                                !pg_strcasecmp(fnname,"type"))) {
                need(!fn->agg_star && !fn->agg_distinct && !fn->agg_filter && !fn->over &&
                     !fn->agg_order && list_length(fn->args)==1,"invalid metadata function");
                Owner o=owner_of(s,name_of(linitial(fn->args)));
                need((o==REL)==(!pg_strcasecmp(fnname,"type")),"wrong metadata owner");
                f=o==REL ? TYPE_NAME : o==SRC ? SOURCE_LABELS : PEER_LABELS;
                p->native=1;
            } else {
                need((p->expand || p->physical_edges) && p->action==READ_GRAPH && list_length(ret->items)==1 &&
                     list_length(fn->funcname)==1 && !pg_strcasecmp(strVal(linitial(fn->funcname)),"count") &&
                     !fn->agg_distinct && !fn->agg_filter && !fn->over && !fn->agg_order &&
                     (fn->agg_star || (list_length(fn->args)==1 && eq(name_of(linitial(fn->args)),p->expand ? s->edge : s->source))),
                     "expected count(relationship)");
                if (!p->expand) p->native=1;
                f=DEGREE;
            }
        } else if (p->physical_edges && IsA(r->val,ColumnRef)) {
            Owner o=owner_of(s,name_of(r->val));
            f=o==SRC ? SOURCE_OBJECT : o==DST ? PEER_OBJECT : REL_OBJECT;
            p->native=1;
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
    LabelSyntax labels={0};
    List *ast=og_parse(catalog->physical_edges ? label_syntax(query,&labels) : query);
    memset(p,0,sizeof(*p));
    p->physical_edges=catalog->physical_edges;
    p->repeat=1;
    bool unwind=false;
    Scope s={.map=catalog,.p=p,.labels=&labels};
    for (int i=0;i<list_length(ast)-1;i++) {
        Node *n=list_nth(ast,i);
        need(n && !s.returned,"unexpected clause after RETURN");
        if (is_ag_node(n,cypher_return)) {
            if (labels.update_only && i==list_length(ast)-2) continue;
            need(!s.with || p->action==DROP_EDGE || p->action==DROP_NODE,"expected DELETE after WITH");
            project(&s,(cypher_return *)n);
        } else if (is_ag_node(n,cypher_set) && !s.with) assign(&s,(cypher_set *)n);
        else {
            need(p->action==READ_GRAPH && (!s.with || is_ag_node(n,cypher_delete)),"unexpected write clause");
            if (is_ag_node(n,cypher_unwind)) {
                // Bounded range with an invariant CREATE body. typed_value
                // rejects any reference to the iterator in the property map.
                ResTarget *target=((cypher_unwind *)n)->target;
                need(p->physical_edges && i==0 && list_length(ast)==3 &&
                     is_ag_node(lsecond(ast),cypher_create) && IsA(target->val,FuncCall),
                     "expected UNWIND range(...) AS var CREATE (...)");
                FuncCall *fn=(FuncCall *)target->val;
                need(list_length(fn->funcname)==1 && !pg_strcasecmp(strVal(linitial(fn->funcname)),"range")
                     && list_length(fn->args)==2 && !fn->agg_distinct && !fn->agg_order &&
                     !fn->agg_filter && !fn->over,"expected a two-argument range");
                Input lo=value(linitial(fn->args)),hi=value(lsecond(fn->args));
                need(!lo.param && !hi.param,"expected constant range bounds");
                uint64_t span=hi.literal<lo.literal ? 0 : (uint64_t)hi.literal-(uint64_t)lo.literal;
                need(span<1000,"at most 1000 UNWIND rows supported");
                p->repeat=hi.literal<lo.literal ? 0 : (int)span+1;
                unwind=true;
            } else if (is_ag_node(n,cypher_match)) {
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
    if (labels.variable) {
        need(!p->expand && p->action==READ_GRAPH && eq(labels.variable,s.source),
             "label change needs one matched vertex");
        p->native=1;
        p->action=CHANGE_NODE;
        p->remove_labels=labels.remove;
        for (int i=0;i<labels.edit.count;i++) {
            need(!eq(labels.edit.names[i],catalog->vertex),"base label is immutable");
            p->edited[p->edit_count++]=labels.edit.names[i];
        }
    }
    if (p->expand && p->action!=READ_GRAPH)
        for (int i=0;i<p->ncols;i++)
            if (p->out[i]==SOURCE_TS || (p->out[i]>=EXTRA && p->props[p->out[i]-EXTRA].owner!=REL)) {
                need(p->physical_edges,"endpoint projection requires EdgeRef");
                p->native=1;
            }
    if (!p->key.set || (p->expand && p->action!=READ_GRAPH && !p->peer.set)) {
        need(p->physical_edges,"missing vertex kid");
        p->native=1;
    }
    need(!unwind || (p->action==NEW_NODE && !p->key.set && s.source && !*s.source),
         "UNWIND requires an anonymous CREATE without kid");
    need(!s.pair || p->expand,"expected a relationship");
    need(!p->expand || p->action==READ_GRAPH || p->ntypes==1,"write requires one type");
    need(s.source,"missing MATCH or CREATE");
    need(!p->filter.set || p->action==READ_GRAPH,"property comparisons are read-only");
    need(p->action!=READ_GRAPH || p->ncols,"read requires RETURN");
    need((p->action!=DROP_NODE && p->action!=DROP_EDGE) || s.with || !p->ncols,
         "project deleted properties with WITH before DELETE");
}

#include "match_bind.inc"
