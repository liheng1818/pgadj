/*
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements. See NOTICE and LICENSE in this directory.
 * Licensed under the Apache License, Version 2.0.
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * pgadj adaptation of AGE's clause/entity analysis and projection grouping.
 * Bind the checked parse tree before lowering: no AGE catalog, agtype, RangeVar
 * or JOIN construction. The graph catalog comes from the frozen generation.
 */
#include "postgres.h"
#include "miscadmin.h"
#include "catalog/pg_type_d.h"
#include "nodes/makefuncs.h"
#include "parser/parse_node.h"
#include "parser/cypher_transform_entity.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "utils/json.h"
#include "utils/fmgroids.h"
#include "utils/fmgrprotos.h"
#include "binder.h"

typedef JsonbValue J;
typedef cypher_parsestate Scope;
typedef enum {
    UNKNOWN, VERTEX, EDGE, PATH, LISTVAL, RECORDVAL, NUMBER, STRINGVAL, BOOLVAL, DATEVAL
} Kind;
static const char *const names[] = {
    "null","vertex","edge","path","list","map","number","text","boolean","datetime"
};
typedef struct BoundValue Value;
typedef struct Field {
    char *name;
    Value *type;
} Field;
struct BoundValue {
    Kind kind;
    int slot;
    bool nullable;
    const char *label;
    int id;
    J *edge;
    Value *element;
    List *fields;
};
typedef struct {
    J cfg, params;
    J *labels, *rels, *props;
    Oid v,e;
    int cover, vertex_attr;
    bool snb;
    int next, clause, depth;
    bool allow_agg;
    StringInfo events;
} Binder;
#define fail(...) ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg(__VA_ARGS__)))
#define check(c,...) do { if (!(c)) fail(__VA_ARGS__); } while(0)
#define add(...) appendStringInfo(b->events,__VA_ARGS__)
#define word(s) json_word(b->events,(s))

static void
json_word(StringInfo out, const char *s)
{
    if (s) escape_json(out,s);
    else appendStringInfoString(out,"null");
}

static J *
key(J *v, const char *k)
{
    if (!v || v->type!=jbvBinary || !JsonContainerIsObject(v->val.binary.data))
        return NULL;
    return getKeyJsonValueFromContainer(v->val.binary.data,k,strlen(k),NULL);
}

static int
size_of(J *arr)
{
    check(arr && arr->type==jbvBinary && JsonContainerIsArray(arr->val.binary.data),
          "expected a list in graph mapping");
    return JsonContainerSize(arr->val.binary.data);
}

static J *
at(J *arr, int i)
{
    check(i>=0 && i<size_of(arr),"invalid graph descriptor");
    return getIthJsonbValueFromContainer(arr->val.binary.data,i);
}

static char *
text_of(J *v)
{
    if (!v || v->type==jbvNull) return NULL;
    check(v->type==jbvString,"expected text in graph mapping");
    return pnstrdup(v->val.string.val,v->val.string.len);
}

static int64
number(J *v)
{
    check(v && v->type==jbvNumeric,"expected integer in graph mapping");
    return DatumGetInt64(DirectFunctionCall1(numeric_int8,NumericGetDatum(v->val.numeric)));
}

static void
event(Binder *b, const char *op)
{
    if (b->events->len>1) add(",");
    add("{\"clause\":%d,\"op\":\"%s\"",b->clause,op);
}

static Value *
value(Kind t)
{
    Value *v=palloc0(sizeof(*v));
    v->kind=t;
    v->nullable=t==UNKNOWN;
    return v;
}

static Value *
list_of(Value *e)
{
    Value *v=value(LISTVAL);
    v->element=e;
    return v;
}

static Value *
element(Value *v)
{
    check(v->kind==LISTVAL || v->kind==UNKNOWN,"list required, got %s",names[v->kind]);
    return v->element ? v->element : value(UNKNOWN);
}

static void
expect(Value *v, Kind k, const char *what)
{
    check(v->kind==UNKNOWN || v->kind==k,"%s expects %s, got %s",what,names[k],names[v->kind]);
}

static void
describe(Binder *b, Value *v)
{
    add(",\"slot\":%d,\"kind\":\"%s\",\"nullable\":%s",v->slot,names[v->kind],
        v->nullable?"true":"false");
    if (v->label) {
        add(",\"label\":"); word(v->label);
        if (v->kind==VERTEX && key(b->labels,v->label)) {
            J *ids=key(b->labels,v->label);
            if (ids->type==jbvBinary) {
                add(",\"label_ids\":");
                JsonbToCString(b->events,ids->val.binary.data,ids->val.binary.len);
            } else add(",\"label_id\":%d",v->id);
        }
    }
    if (v->kind==EDGE) add(",\"type_id\":%d",v->id);
    if (v->element) add(",\"element\":\"%s\"",names[v->element->kind]);
}

/* AGE's entity table owns variable identity. Alias declarations need their
 * own name and slot; never mutate a parse node used by an earlier clause. */
static Value *
declare_slot(Binder *b, Scope *s, char *name, Value *source)
{
    Value *v=palloc(sizeof(*v));
    transform_entity *e;
    Node *n;
    enum transform_entity_type type;
    *v=*source;
    v->slot=++b->next;
    if (v->kind==VERTEX) {
        cypher_node *a=make_ag_node(cypher_node);
        a->name=name; n=(Node *)a; type=ENT_VERTEX;
    } else if (v->kind==EDGE) {
        cypher_relationship *a=make_ag_node(cypher_relationship);
        a->name=name; n=(Node *)a; type=ENT_EDGE;
    } else if (v->kind==PATH) {
        cypher_path *a=make_ag_node(cypher_path);
        a->var_name=name; n=(Node *)a; type=ENT_PATH;
    } else {
        n=(Node *)makeString(name); type=ENT_SCALAR;
    }
    if (name) {
        ListCell *lc;
        foreach(lc,s->entities)
            check(strcmp(get_entity_name(lfirst(lc)),name),"duplicate variable or alias: %s",name);
        e=make_transform_entity(s,type,n,NULL);
        e->binding=v;
        s->entities=lappend(s->entities,e);
    }
    event(b,"slot"); add(",\"name\":"); word(name); describe(b,v);
    if (source->slot) add(",\"from\":%d",source->slot);
    add("}");
    return v;
}

static Value *
lookup(Binder *b, Scope *s, char *name)
{
    transform_entity *e=find_variable(s,name);
    check(e,"unbound variable: %s",name);
    event(b,"use"); add(",\"name\":"); word(name);
    add(",\"slot\":%d}",e->binding->slot);
    return e->binding;
}

static Value *bind_expr(Binder *,Scope *,Node *);
static Value *bind_pattern(Binder *,Scope *,cypher_path *,bool);

static bool
includes(Binder *b, AttrNumber att, const char *col)
{
    J *cols=key(&b->cfg,"include");
    if (att==b->vertex_attr) return true;
    for (int i=0;i<size_of(cols);i++) {
        char *c=text_of(at(cols,i));
        if (c && !strcmp(c,col)) return true;
    }
    return false;
}

static Value *
property(Binder *b, Value *owner, const char *name)
{
    Oid rel,oid;
    AttrNumber att;
    bool candidate;
    const char *col;
    Value *v;
    J *spec=NULL;
    if (owner->kind==RECORDVAL) {
        ListCell *lc;
        foreach(lc,owner->fields) {
            Field *f=lfirst(lc);
            if (!strcmp(f->name,name)) return f->type;
        }
        fail("unknown map key: %s",name);
    }
    if (owner->kind==DATEVAL && (!strcmp(name,"day") || !strcmp(name,"month") || !strcmp(name,"year")))
        return value(NUMBER);
    if (owner->kind==EDGE) {
        char *k=text_of(key(owner->edge,"property"));
        check(k && !strcmp(k,name) && b->cover,"unknown relationship property: %s",name);
        rel=b->e; att=b->cover>>16;
        col=get_attname(rel,att,true);
        candidate=owner->id==(b->cover&65535);
    } else {
        check(owner->kind==VERTEX,"expected vertex or edge for property %s",name);
        spec=key(b->props,name);
        check(spec,"unknown vertex property: %s",name);
        col=text_of(at(spec,0));
        check(col,"missing column for %s",name);
        if (b->snb && owner->label) {
            J *allowed=key(key(&b->cfg,"columns"),owner->label);
            bool found=false;
            if (allowed) {
                for (int i=0;i<size_of(allowed);i++) {
                    const char *c=text_of(at(allowed,i));
                    if (c && !strcmp(c,col)) found=true;
                }
                check(found,"unknown %s property: %s",owner->label,name);
            }
        }
        rel=b->v; att=get_attnum(rel,col);
        candidate=includes(b,att,col);
    }
    check(col && att>0,"missing heap column for %s",name);
    oid=get_atttype(rel,att);
    switch (oid) {
        case INT8OID: case INT4OID: v=value(NUMBER); break;
        case TEXTOID: case VARCHAROID: v=value(STRINGVAL); break;
        case BOOLOID: v=value(BOOLVAL); break;
        default: fail("unsupported PostgreSQL property type for %s",name);
    }
    if (spec && text_of(at(spec,2))) v=list_of(v);
    v->nullable=true;
    event(b,"property");
    add(",\"owner\":%d,\"relation\":\"%s\",\"key\":",owner->slot,owner->kind==EDGE?"edge":"vertex");
    word(name); add(",\"column\":"); word(col);
    add(",\"heap_oid\":%u,\"attnum\":%d,\"type_oid\":%u,\"pg_type\":",rel,att,oid);
    word(format_type_be(oid));
    add(",\"inline_candidate\":%s,\"heap_tid_candidate\":true}",candidate?"true":"false");
    return v;
}

static void
map_checks(Binder *b, Scope *s, Value *owner, Node *n)
{
    if (n) {
        List *kv=((cypher_map *)n)->keyvals;
        for (int i=0;i<list_length(kv);i+=2) {
            const char *k=strVal(list_nth(kv,i));
            Value *lhs=property(b,owner,k);
            Value *rhs=bind_expr(b,s,list_nth(kv,i+1));
            expect(rhs,lhs->kind,k);
        }
    }
}

static Value *
vertex(Binder *b, Scope *s, cypher_node *n, const char *hint, bool optional)
{
    transform_entity *prior=n->name ? find_variable(s,n->name) : NULL;
    const char *label=n->label ? n->label : hint;
    J *spec=label ? key(b->labels,label) : NULL;
    Value *v;
    if (n->label) check(spec,"unknown vertex label: %s",n->label);
    if (prior) {
        v=lookup(b,s,n->name);
        check(v->kind==VERTEX,"variable is not a vertex: %s",n->name);
        if (n->label && v->id && spec->type==jbvNumeric)
            check(number(spec)==v->id,"conflicting labels for %s",n->name);
    } else {
        v=value(VERTEX);
        v->label=label;
        v->id=spec && spec->type==jbvNumeric ? (int)number(spec) : 0;
        v->nullable=optional;
        v=declare_slot(b,s,n->name,v);
    }
    map_checks(b,s,v,n->props);
    return v;
}

static bool
compatible(int a, int z, int dir, int left, int right)
{
    return (dir>=0 && (!left || left==a) && (!right || right==z)) ||
           (dir<=0 && (!left || left==z) && (!right || right==a));
}

static J *
resolve_edge(Binder *b, const char *tag, int dir, int left, int right)
{
    J *choices=key(b->rels,tag);
    J *found=NULL;
    check(choices,"unknown relationship: %s",tag);
    if (size_of(choices)==1) return at(choices,0);
    for (int i=0;i<size_of(choices);i++) {
        J *alt=at(choices,i);
        J *pairs=key(alt,"pairs");
        bool hit=false;
        if (b->snb) {
            int src=dir<0?right:left;
            hit=(src==6)==(number(key(alt,"id"))==14);
        } else for (int j=0;j<size_of(pairs);j++) {
            J *pair=at(pairs,j);
            if (compatible(number(at(pair,0)),number(at(pair,1)),dir,left,right)) hit=true;
        }
        if (hit) {
            check(!found,"ambiguous relationship: %s",tag);
            found=alt;
        }
    }
    check(found,"unresolved relationship: %s",tag);
    return found;
}

static Value *
bind_pattern(Binder *b, Scope *s, cypher_path *p, bool optional)
{
    List *nodes=p->path;
    Value *left=vertex(b,s,linitial(nodes),NULL,optional);
    Value *result=value(PATH);
    result->nullable=optional;
    if (p->selector)
        check(list_length(nodes)==3 && ((cypher_relationship *)lsecond(nodes))->varlen,
              "shortest path requires a variable-length relationship");
    for (int i=1;i<list_length(nodes);i+=2) {
        cypher_relationship *r=list_nth(nodes,i);
        cypher_node *dest=list_nth(nodes,i+1);
        transform_entity *old=dest->name ? find_variable(s,dest->name) : NULL;
        J *label=dest->label ? key(b->labels,dest->label) : NULL;
        int rid=label && label->type==jbvNumeric ? (int)number(label) :
                old ? old->binding->id : 0;
        A_Indices *bounds=(A_Indices *)r->varlen;
        int lo=bounds?intVal(&((A_Const *)bounds->lidx)->val):1;
        int hi=bounds?(bounds->uidx?intVal(&((A_Const *)bounds->uidx)->val):-1):1;
        ListCell *lc;
        Value *rel=value(EDGE);
        Value *right;
        const char *hint=NULL;
        check(r->types,"relationship type required");
        check(!r->name || !find_variable(s,r->name),"relationship variable already declared: %s",r->name);
        check(list_length(r->types)==1 || b->snb,"multiple relationship types need a compatible rule");
        rel->nullable=optional;
        foreach(lc,r->types) {
            char *tag=strVal(lfirst(lc));
            J *alt=resolve_edge(b,tag,r->dir,left->id,rid);
            int id=(int)number(key(alt,"id"));
            check(id>0 && id<=32767,"invalid edge type");
            if (lc==list_head(r->types)) {
                rel->label=tag; rel->id=id; rel->edge=alt;
                if (b->snb && list_length(r->types)==1)
                    hint=text_of(key(alt,r->dir<0?"src":"dst"));
            }
            event(b,"expand");
            add(",\"left\":%d,\"edge\":%d,\"right_label\":%d,\"tag\":",left->slot,b->next+1,rid);
            word(tag); add(",\"type_id\":%d,\"direction\":",id);
            word(r->dir<0?"IN":r->dir>0?"OUT":"BOTH");
            add(",\"min\":%d,\"max\":",lo);
            if (hi<0) add("null"); else add("%d",hi);
            add(",\"selector\":"); word(p->selector);
            add(",\"optional\":%s,\"source\":",optional?"true":"false"); word(text_of(key(alt,"src")));
            add(",\"target\":"); word(text_of(key(alt,"dst")));
            add("}");
        }
        if (bounds && r->name) {
            Value *list=list_of(rel);
            list->nullable=optional;
            rel->slot=declare_slot(b,s,r->name,list)->slot;
        } else rel=declare_slot(b,s,r->name,rel);
        map_checks(b,s,rel,r->props);
        right=vertex(b,s,dest,hint,optional);
        event(b,"endpoints");
        add(",\"left\":%d,\"edge\":%d,\"right\":%d}",left->slot,rel->slot,right->slot);
        left=right;
    }
    if (p->var_name) {
        check(!find_variable(s,p->var_name),"duplicate path variable: %s",p->var_name);
        result=declare_slot(b,s,p->var_name,result);
    }
    return result;
}


static Value *
function_type(Binder *b, Scope *s, const char *name, List *args, bool star, bool distinct)
{
    int argc=list_length(args);
    ListCell *lc;
    Value *v=value(UNKNOWN), *out;
#define fn(n) (pg_strcasecmp(name,n)==0)
    bool agg=fn("count") || fn("sum") || fn("min") || fn("max") || fn("collect") || fn("avg");
    check(!distinct || agg,"DISTINCT requires an aggregate");
    check(star ? (fn("count") && !argc && !distinct) :
          fn("coalesce") ? argc>0 : fn("pi") ? !argc :
          fn("replace") ? argc==3 : fn("left") || fn("right") ? argc==2 : argc==1,
          "invalid arguments for %s",name);
    if (agg) {
        check(b->allow_agg && !b->depth,"aggregate in invalid context: %s",name);
        b->depth++;
        s->exprHasAgg=true;
    }
    foreach(lc,args) {
        Value *x=bind_expr(b,s,lfirst(lc));
        if (v->kind==UNKNOWN) v=x;
    }
    if (agg) b->depth--;
    if (fn("count") || fn("tointeger") || fn("tofloat") || fn("pi")) out=value(NUMBER);
    else if (fn("min") || fn("max") || fn("coalesce")) out=v;
    else if (fn("collect")) out=list_of(v);
    else if (fn("head")) out=element(v);
    else if (fn("sum") || fn("avg") || fn("abs") || fn("floor") || fn("ceil") ||
             fn("sqrt") || fn("round") || fn("sign") || fn("sin") || fn("cos") || fn("exp")) {
        expect(v,NUMBER,name); out=value(NUMBER);
    } else if (fn("datetime")) {
        expect(v,RECORDVAL,name); out=value(DATEVAL);
    } else if (fn("length") || fn("size")) {
        check(v->kind==UNKNOWN || v->kind==STRINGVAL ||
              v->kind==(fn("length")?PATH:LISTVAL),"invalid input for %s",name);
        out=value(NUMBER);
    } else if (fn("nodes") || fn("relationships")) {
        expect(v,PATH,name); out=list_of(value(fn("nodes")?VERTEX:EDGE));
    } else if (fn("startnode") || fn("endnode")) {
        expect(v,EDGE,name); out=value(VERTEX);
    } else if (fn("lower") || fn("upper") || fn("tolower") || fn("toupper") ||
               fn("left") || fn("right") || fn("replace") || fn("reverse") || fn("trim")) {
        expect(v,STRINGVAL,name); out=value(STRINGVAL);
    } else {
        fail("unsupported function: %s",name);
        return NULL;
    }
    event(b,"function"); add(",\"name\":"); word(name);
    add(",\"aggregate\":%s,\"result\":\"%s\"}",agg?"true":"false",names[out->kind]);
    return out;
#undef fn
}

static Value *
binary_type(Binder *b, Scope *s, A_Expr_Kind kind, List *name, Node *l, Node *r)
{
    char *op=strVal(linitial(name));
    Value *a=bind_expr(b,s,l);
    Value *z=bind_expr(b,s,r);
    if (kind==AEXPR_IN || !strcmp(op,"IN")) {
        Value *el=element(z);
        if (el->kind!=UNKNOWN) expect(a,el->kind,"IN");
    } else if (!strcmp(op,"XOR")) {
        expect(a,BOOLVAL,op); expect(z,BOOLVAL,op);
    } else if (strchr("+-*/%^",op[0])) {
        if (op[0]=='+' && (a->kind==STRINGVAL || a->kind==LISTVAL)) {
            expect(z,a->kind,op); return a;
        }
        expect(a,NUMBER,op); expect(z,NUMBER,op); return value(NUMBER);
    }
    return value(BOOLVAL);
}

static Value *
bind_expr(Binder *b, Scope *s, Node *n)
{
    ListCell *lc;
    Value *v;
    bool allow=b->allow_agg;
    Scope *child;
    check_stack_depth();
    if (!n) return value(UNKNOWN);
    if (IsA(n,A_Const)) {
        A_Const *a=(A_Const *)n;
        return value(a->isnull?UNKNOWN:IsA(&a->val,String)?STRINGVAL:
                     IsA(&a->val,Boolean)?BOOLVAL:NUMBER);
    }
    if (IsA(n,ColumnRef))
        return lookup(b,s,strVal(linitial(((ColumnRef *)n)->fields)));
    if (IsA(n,A_Indirection)) {
        A_Indirection *a=(A_Indirection *)n;
        v=bind_expr(b,s,a->arg);
        foreach(lc,a->indirection) {
            Node *f=lfirst(lc);
            if (IsA(f,String)) v=property(b,v,strVal(f));
            else {
                expect(bind_expr(b,s,((A_Indices *)f)->uidx),NUMBER,"index");
                v=element(v);
            }
        }
        return v;
    }
    if (IsA(n,A_Expr)) {
        A_Expr *a=(A_Expr *)n;
        return binary_type(b,s,a->kind,a->name,a->lexpr,a->rexpr);
    }
    if (is_ag_node(n,cypher_comparison_aexpr)) {
        cypher_comparison_aexpr *a=(cypher_comparison_aexpr *)n;
        return binary_type(b,s,a->kind,a->name,a->lexpr,a->rexpr);
    }
    if (IsA(n,BoolExpr) || is_ag_node(n,cypher_comparison_boolexpr)) {
        List *args=IsA(n,BoolExpr)?((BoolExpr *)n)->args:((cypher_comparison_boolexpr *)n)->args;
        foreach(lc,args) expect(bind_expr(b,s,lfirst(lc)),BOOLVAL,"logical operator");
        return value(BOOLVAL);
    }
    if (IsA(n,NullTest)) {
        bind_expr(b,s,(Node *)((NullTest *)n)->arg);
        return value(BOOLVAL);
    }
    if (IsA(n,FuncCall)) {
        FuncCall *f=(FuncCall *)n;
        return function_type(b,s,strVal(linitial(f->funcname)),f->args,f->agg_star,f->agg_distinct);
    }
    if (IsA(n,CoalesceExpr))
        return function_type(b,s,"coalesce",((CoalesceExpr *)n)->args,false,false);
    if (IsA(n,CaseExpr)) {
        CaseExpr *c=(CaseExpr *)n;
        bind_expr(b,s,(Node *)c->arg);
        v=bind_expr(b,s,(Node *)c->defresult);
        foreach(lc,c->args) {
            CaseWhen *w=lfirst(lc);
            Value *cond=bind_expr(b,s,(Node *)w->expr);
            Value *result=bind_expr(b,s,(Node *)w->result);
            if (!c->arg) expect(cond,BOOLVAL,"CASE WHEN");
            if (v->kind==UNKNOWN) v=result;
        }
        return v;
    }
    if (is_ag_node(n,cypher_param)) {
        char *name=((cypher_param *)n)->name;
        J *p=key(&b->params,name);
        check(p,"missing parameter: %s",name);
        if (p->type==jbvBinary) {
            for (int i=0;i<size_of(p);i++)
                check(at(p,i)->type==jbvNumeric,"expected numeric list");
            v=list_of(value(NUMBER));
        } else v=value(p->type==jbvString?STRINGVAL:p->type==jbvBool?BOOLVAL:
                       p->type==jbvNumeric?NUMBER:UNKNOWN);
        event(b,"parameter"); add(",\"name\":"); word(name);
        add(",\"kind\":\"%s\"}",names[v->kind]);
        return v;
    }
    if (is_ag_node(n,cypher_list)) {
        bool mixed=false;
        v=value(UNKNOWN);
        foreach(lc,((cypher_list *)n)->elems) {
            Value *item=bind_expr(b,s,lfirst(lc));
            if (v->kind==UNKNOWN) v=item;
            if (v->kind!=item->kind && item->kind!=UNKNOWN) mixed=true;
        }
        return list_of(mixed?value(UNKNOWN):v);
    }
    if (is_ag_node(n,cypher_map)) {
        List *kv=((cypher_map *)n)->keyvals;
        v=value(RECORDVAL);
        for (int i=0;i<list_length(kv);i+=2) {
            Field *f=palloc(sizeof(*f));
            f->name=strVal(list_nth(kv,i));
            f->type=bind_expr(b,s,list_nth(kv,i+1));
            v->fields=lappend(v->fields,f);
        }
        return v;
    }
    /* Isolate symbols introduced by comprehensions, reductions and EXISTS. */
    child=make_cypher_parsestate(s);
    b->allow_agg=false;
    if (IsA(n,SubLink)) {
        Node *x=((SubLink *)n)->subselect;
        if (is_ag_node(x,cypher_list_comprehension)) v=bind_expr(b,s,x);
        else {
            List *patterns=is_ag_node(x,cypher_sub_pattern)?((cypher_sub_pattern *)x)->pattern:
                ((cypher_match *)linitial(((cypher_sub_query *)x)->query))->pattern;
            bind_pattern(b,child,linitial(patterns),false);
            v=value(BOOLVAL);
        }
    } else if (is_ag_node(n,cypher_list_comprehension)) {
        cypher_list_comprehension *c=(cypher_list_comprehension *)n;
        if (c->varname)
            v=declare_slot(b,child,c->varname,element(bind_expr(b,s,c->expr)));
        else v=bind_pattern(b,child,(cypher_path *)c->expr,false);
        if (c->where) expect(bind_expr(b,child,c->where),BOOLVAL,"WHERE");
        v=list_of(c->mapping_expr?bind_expr(b,child,c->mapping_expr):v);
    } else if (is_ag_node(n,cypher_reduce)) {
        cypher_reduce *r=(cypher_reduce *)n;
        Value *init=bind_expr(b,s,r->init_expr);
        declare_slot(b,child,r->acc_varname,init);
        declare_slot(b,child,r->elem_varname,element(bind_expr(b,s,r->list_expr)));
        v=bind_expr(b,child,r->body_expr);
        if (init->kind!=UNKNOWN) expect(v,init->kind,"reduce");
    } else if (is_ag_node(n,cypher_predicate_function)) {
        cypher_predicate_function *p=(cypher_predicate_function *)n;
        declare_slot(b,child,p->varname,element(bind_expr(b,s,p->expr)));
        expect(bind_expr(b,child,p->where),BOOLVAL,"predicate");
        v=value(BOOLVAL);
    } else {
        fail("unbound expression");
        return NULL;
    }
    free_cypher_parsestate(child);
    b->allow_agg=allow;
    return v;
}


/* Adapt AGE's exprHasAgg grouping pass to emit ordinal keys for the lowering
 * layer. Only the projected slots survive a WITH boundary. */
static Scope *
project(Binder *b, Scope *s, List *items, bool distinct, List *order, Node *skip,
        Node *limit, Node *where, bool final)
{
    Scope *next=make_cypher_parsestate(NULL);
    StringInfo cols=makeStringInfo(), keys=makeStringInfo();
    ListCell *lc;
    bool aggregate=false;
    int i=0;
    b->allow_agg=true;
    foreach(lc,items) {
        ResTarget *t=lfirst(lc);
        char *alias=t->name;
        Value *v;
        s->exprHasAgg=false;
        v=bind_expr(b,s,t->val);
        if (!alias && IsA(t->val,ColumnRef))
            alias=strVal(linitial(((ColumnRef *)t->val)->fields));
        if (!alias && final && !b->snb && IsA(t->val,A_Indirection)) {
            Node *last=llast(((A_Indirection *)t->val)->indirection);
            if (IsA(last,String)) alias=strVal(last);
        }
        check(alias || final,"WITH requires aliases");
        if (!alias) alias=psprintf("c%d",i);
        declare_slot(b,next,alias,v);
        if (i++) appendStringInfoChar(cols,',');
        escape_json(cols,alias);
        if (s->exprHasAgg) aggregate=true;
        else appendStringInfo(keys,"%s%d",keys->len?",":"",i);
    }
    b->allow_agg=false;
    if (!aggregate && !distinct) next->pstate.parentParseState=&s->pstate;
    if (where) expect(bind_expr(b,next,where),BOOLVAL,"WITH WHERE");
    foreach(lc,order) bind_expr(b,next,((SortBy *)lfirst(lc))->node);
    next->pstate.parentParseState=NULL;
    if (skip || limit) {
        Scope *empty=make_cypher_parsestate(NULL);
        if (skip) expect(bind_expr(b,empty,skip),NUMBER,"SKIP");
        if (limit) expect(bind_expr(b,empty,limit),NUMBER,"LIMIT");
        free_cypher_parsestate(empty);
    }
    event(b,"project");
    add(",\"clause_type\":\"%s\",\"aggregate\":%s,\"keys\":[%s],\"columns\":[%s]}",
        final?"RETURN":"WITH",aggregate?"true":"false",keys->data,cols->data);
    free_cypher_parsestate(s);
    return next;
}

void
pgadj_bind_tree(StringInfo dest, List *clauses, Jsonb *catalog, Jsonb *params)
{
    Binder state={0};
    Binder *b=&state;
    Scope *s=make_cypher_parsestate(NULL);
    ListCell *lc;
    check(JB_ROOT_IS_OBJECT(params),"expected parameter object");
    JsonbToJsonbValue(catalog,&b->cfg);
    JsonbToJsonbValue(params,&b->params);
    b->v=number(key(&b->cfg,"v"));
    b->e=number(key(&b->cfg,"e"));
    b->cover=number(key(&b->cfg,"cover"));
    b->vertex_attr=number(key(&b->cfg,"vertex_attr"));
    b->labels=key(&b->cfg,"labels");
    b->rels=key(&b->cfg,"relationships");
    b->props=key(&b->cfg,"properties");
    b->snb=key(&b->cfg,"snb")!=NULL;
    b->events=makeStringInfo();
    add("[");
    foreach(lc,clauses) {
        Node *n=lfirst(lc);
        b->clause++;
        CHECK_FOR_INTERRUPTS();
        if (is_ag_node(n,cypher_match)) {
            cypher_match *m=(cypher_match *)n;
            ListCell *p;
            foreach(p,m->pattern) bind_pattern(b,s,lfirst(p),m->optional);
            if (m->where) expect(bind_expr(b,s,m->where),BOOLVAL,"WHERE");
        } else if (is_ag_node(n,cypher_unwind)) {
            ResTarget *t=((cypher_unwind *)n)->target;
            check(!find_variable(s,t->name),"duplicate UNWIND variable: %s",t->name);
            declare_slot(b,s,t->name,element(bind_expr(b,s,t->val)));
        } else if (is_ag_node(n,cypher_with)) {
            cypher_with *w=(cypher_with *)n;
            s=project(b,s,w->items,w->distinct,w->order_by,w->skip,w->limit,w->where,false);
        } else {
            cypher_return *r=(cypher_return *)n;
            s=project(b,s,r->items,r->distinct,r->order_by,r->skip,r->limit,NULL,true);
        }
        check(b->events->len<8*1024*1024,"bound program exceeds 8 MiB");
    }
    free_cypher_parsestate(s);
    add("]");
    appendStringInfo(dest,"{\"binder\":\"age-pgadj-c\",\"graph_id\":" INT64_FORMAT
        ",\"generation\":" INT64_FORMAT ",\"revision\":" INT64_FORMAT ",\"events\":%s}",
        number(key(&b->cfg,"graph")),number(key(&b->cfg,"generation")),
        number(key(&b->cfg,"revision")),b->events->data);
}
