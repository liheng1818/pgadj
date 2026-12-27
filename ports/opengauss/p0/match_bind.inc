/* PG18 Cypher AST -> slot program. Shared scanner, labels, literals, physical
 * property rules and bounds with the existing binders. No query text tests. */
#include "match.h"
#define PGADJ_CHECK_BOUND need
#include "hop_bounds.h"
#undef PGADJ_CHECK_BOUND

static int lookup_match(MatchProgram *p,const char *name) {
    for (int i=0;i<p->nslots;i++) if (eq(name,p->slots[i].name)) return i;
    return -1;
}
static int match_slot(MatchProgram *p,const char *name,MatchKind kind) {
    int i=lookup_match(p,name);
    if (i>=0) {
        need(kind==GM_VERTEX && p->slots[i].kind==kind,"duplicate or conflicting binding");
        return i;
    }
    need(p->nslots<GM_SLOTS,"too many graph slots");
    MatchSlot *s=&p->slots[p->nslots];
    s->name=name;
    s->kind=kind;
    s->fields=palloc0(sizeof(GraphPlan));
    s->fields->native=s->fields->physical_edges=1;
    return p->nslots++;
}
static Field match_field(MatchSlot *s,const char *name) {
    need(s->kind==GM_VERTEX || s->kind==GM_EDGE,"property requires a vertex or edge");
    Scope scope={.p=s->fields};
    return column(&scope,s->kind==GM_VERTEX ? SRC : REL,name);
}
static void match_map(MatchSlot *s,Node *props) {
    if (!props) return;
    need(is_ag_node(props,cypher_map),"expected a property map");
    List *pairs=((cypher_map *)props)->keyvals;
    for (int i=0;i<list_length(pairs);i+=2) {
        Field f=match_field(s,strVal(list_nth(pairs,i)));
        condition(s->fields,f,list_nth(pairs,i+1),2);
    }
}
static void match_label(GraphPlan *g,const char *label) {
    if (!label) return;
    for (int i=0;i<g->nlabels[0];i++) if (eq(label,g->labels[0][i])) return;
    need(g->nlabels[0]<MAX_LABELS,"too many vertex labels");
    g->labels[0][g->nlabels[0]++]=label;
}
static void match_path(MatchProgram *p,cypher_path *path,LabelSyntax *labels) {
    need(is_ag_node(path,cypher_path) && !path->selector,"expected an ordinary path");
    int first=p->nsteps, last=-1;
    if (path->var_name) {
        need(!p->nslots,"only one named path per region");
        match_slot(p,path->var_name,GM_PATH);
    }
    for (int i=0;i<list_length(path->path);i+=2) {
        cypher_node *v=list_nth(path->path,i);
        need(is_ag_node(v,cypher_node) && !v->use_equals,"expected node pattern");
        int to=match_slot(p,v->name,GM_VERTEX);
        GraphPlan *g=p->slots[to].fields;
        match_label(g,v->label);
        match_label(g,v->second_label);
        for (int j=0;j<labels->nodes;j++) {
            LabelList *extra=labels->extra+j;
            if (extra->location==v->location)
                for (int k=0;k<extra->count;k++) match_label(g,extra->names[k]);
        }
        match_map(&p->slots[to],v->props);
        if (last<0) {
            if (!first) p->anchor=to;
        } else {
            cypher_relationship *r=list_nth(path->path,i-1);
            need(is_ag_node(r,cypher_relationship) && !r->use_equals,"expected relationship");
            need(p->nsteps<GM_STEPS,"too many pattern segments");
            MatchStep *e=&p->steps[p->nsteps++];
            e->ordinal=p->nsteps-1;
            e->from=last;
            e->to=to;
            e->direction=r->dir;
            e->edge=match_slot(p,r->name,r->varlen ? GM_LIST : GM_EDGE);
            GraphPlan *rel=p->slots[e->edge].fields;
            need(list_length(r->types)<=MAX_TYPES,"too many relationship types");
            ListCell *t;
            foreach(t,r->types) rel->types[rel->ntypes++]=strVal(lfirst(t));
            match_map(&p->slots[e->edge],r->props);
            e->lo=e->hi=1;
            if (r->varlen) {
                A_Indices *b=(A_Indices *)r->varlen;
                need(IsA(b,A_Indices),"invalid hop bounds");
                e->lo=bound_int(b->lidx);
                e->hi=b->uidx ? bound_int(b->uidx) : INT_MAX;
                need(e->lo>=0 && e->hi>=e->lo,"invalid hop range");
                e->search=GM_DFS;
            }
        }
        last=to;
    }
}
static Field match_property(MatchProgram *p,Node *expr,int *slot) {
    need(IsA(expr,A_Indirection),"expected a property");
    A_Indirection *a=(A_Indirection *)expr;
    *slot=lookup_match(p,name_of(a->arg));
    need(*slot>=0 && list_length(a->indirection)==1 && IsA(linitial(a->indirection),String),
         "unbound property");
    return match_field(p->slots+*slot,strVal(linitial(a->indirection)));
}
static void match_where(MatchProgram *p,Node *n) {
    if (!n) return;
    if (IsA(n,BoolExpr) && ((BoolExpr *)n)->boolop==AND_EXPR) {
        ListCell *c;
        foreach(c,((BoolExpr *)n)->args) match_where(p,lfirst(c));
        return;
    }
    int slot;
    if (IsA(n,NullTest)) {
        NullTest *test=(NullTest *)n;
        Field f=match_property(p,(Node*)test->arg,&slot);
        GraphPlan *g=p->slots[slot].fields;
        need(g->ntests<MAX_PROPS,"too many conditions");
        g->tests[g->ntests++]=(Binding){f,{0},test->nulltesttype==IS_NULL ? 7 : 8};
        return;
    }
    need(is_ag_node(n,cypher_comparison_aexpr),"expected a property comparison");
    cypher_comparison_aexpr *e=(cypher_comparison_aexpr *)n;
    need(list_length(e->name)==1,"invalid comparison");
    const char *op=strVal(linitial(e->name));
    Field f=match_property(p,e->lexpr,&slot);
    int cmp=eq(op,"<") ? 1 : eq(op,"=") ? 2 : eq(op,"<=") ? 3 :
            eq(op,">") ? 4 : eq(op,"<>") ? 5 : eq(op,">=") ? 6 : 0;
    condition(p->slots[slot].fields,f,e->rexpr,cmp);
}
static bool match_return(MatchProgram *p,cypher_return *r) {
    need(!r->op && list_length(r->items)>0 && list_length(r->items)<=MAX_OUTPUTS,
         "unsupported graph projection");
    p->distinct=r->distinct;
    ListCell *item;
    foreach(item,r->items) {
        ResTarget *a=lfirst(item);
        MatchColumn *c=p->cols+p->ncols;
        for (int j=0;j<p->ncols;j++) need(!eq(a->name,p->cols[j].alias),"duplicate alias");
        c->alias=a->name;
        c->slot=-1;
        Node *n=a->val;
        if (IsA(n,FuncCall)) {
            FuncCall *f=(FuncCall *)n;
            if (list_length(f->funcname)!=1) return false;
            const char *name=strVal(linitial(f->funcname));
            if (!pg_strcasecmp(name,"count")) c->count=p->aggregate=1;
            else if (!pg_strcasecmp(name,"length") || !pg_strcasecmp(name,"size")) c->length=1;
            else if (!pg_strcasecmp(name,"labels") || !pg_strcasecmp(name,"type")) {
                need(!f->over && !f->agg_order && !f->agg_filter && !f->agg_distinct &&
                     list_length(f->args)==1,"invalid metadata expression");
                c->slot=lookup_match(p,name_of(linitial(f->args)));
                bool rel=!pg_strcasecmp(name,"type");
                need(c->slot>=0 && p->slots[c->slot].kind==(rel ? GM_EDGE : GM_VERTEX),
                     "invalid metadata owner");
                c->field=rel ? TYPE_NAME : SOURCE_LABELS;
                p->ncols++;
                continue;
            } else return false;
            need(!f->over && !f->agg_order && !f->agg_filter,"unsupported aggregate");
            c->unique=f->agg_distinct;
            if (c->count && f->agg_star && !c->unique) { p->ncols++; continue; }
            need(list_length(f->args)==1,"expected one argument");
            n=linitial(f->args);
        }
        if (IsA(n,ColumnRef)) {
            c->slot=lookup_match(p,name_of(n));
            need(c->slot>=0,"unknown graph variable");
            MatchKind kind=p->slots[c->slot].kind;
            if (kind==GM_PATH || kind==GM_LIST) {
                if (c->length) {
                    const char *fn=strVal(linitial(((FuncCall *)a->val)->funcname));
                    need(!pg_strcasecmp(fn,kind==GM_PATH ? "length" : "size"),"wrong length function");
                } else if (!c->count || c->unique) {
                    c->trace=p->traces=1;
                }
            } else need(!c->length,"expected path or edge list");
            c->field=kind==GM_VERTEX ? SOURCE_OBJECT : REL_OBJECT;
        } else {
            need(!c->length,"expected path or edge list");
            c->field=match_property(p,n,&c->slot);
        }
        p->ncols++;
    }
    p->visible=p->ncols;
    foreach(item,r->order_by) {
        SortBy *by=lfirst(item);
        need(p->nsort<MAX_OUTPUTS && by->sortby_nulls==SORTBY_NULLS_DEFAULT &&
             by->sortby_dir!=SORTBY_USING,"invalid sort key");
        int j=0;
        if (IsA(by->node,ColumnRef)) {
            const char *name=name_of(by->node);
            for (;j<p->ncols && !eq(name,p->cols[j].alias);j++);
        } else {
            int slot;
            Field f=match_property(p,by->node,&slot);
            for (;j<p->ncols;j++) if (!p->cols[j].count && p->cols[j].slot==slot && p->cols[j].field==f) break;
            if (j==p->ncols && !p->distinct && !p->aggregate) {
                need(j<MAX_OUTPUTS,"too many hidden sort keys");
                p->cols[j]=(MatchColumn){.slot=slot,.field=f};
                p->ncols++;
            }
        }
        need(j<p->ncols,"ORDER BY requires a projected key");
        p->order[p->nsort++]=(j+1)*(by->sortby_dir==SORTBY_DESC ? -1 : 1);
    }
    if (r->limit) p->limit=value(r->limit);
    if (r->skip) p->skip=value(r->skip);
    return true;
}

#include "match_opt.inc"

MatchProgram *og_match(const char *query) {
    LabelSyntax labels={0};
    List *ast=og_parse(label_syntax(query,&labels));
    int n=list_length(ast)-1;
    if (labels.variable || (n!=2 && n!=3) || !is_ag_node(linitial(ast),cypher_match) ||
        !is_ag_node(list_nth(ast,n-1),cypher_return)) return NULL;
    cypher_with *pass=NULL;
    if (n==3) {
        if (!is_ag_node(lsecond(ast),cypher_with)) return NULL;
        pass=lsecond(ast);
        if (pass->distinct || pass->order_by || pass->skip || pass->limit ||
            list_length(pass->items)!=1) return NULL;
    }
    cypher_match *m=linitial(ast);
    if (m->optional) return NULL;
    MatchProgram *p=palloc0(sizeof(*p));
    ListCell *path;
    foreach(path,m->pattern) {
        match_path(p,lfirst(path),&labels);
        need(p->slots[0].kind!=GM_PATH || list_length(m->pattern)==1,"named path must be independent");
    }
    match_where(p,m->where);
    if (pass) {
        ResTarget *v=linitial(pass->items);
        if (p->nslots!=1 || v->name || !IsA(v->val,ColumnRef) ||
            !eq(name_of(v->val),p->slots[0].name)) return NULL;
        match_where(p,pass->where);
    }
    if (!match_return(p,list_nth(ast,n-1))) return NULL;
    optimize_match(p);
    return p;
}
