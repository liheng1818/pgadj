/*
 * pgadj read front end. Only AGE's syntax tree lives in this memory context.
 * Return the pgadj IR, not an AGE expression or PostgreSQL executable text.
 * For the existing binder the wire representation distinguishes immutable
 * tuples ({"#":[...]}) from variable length lists. '#' is not a valid key.
 * The diagnostic SQL function emits ordinary arrays instead.
 */
#include "postgres.h"
#include "fmgr.h"
#include "miscadmin.h"
#include "nodes/cypher_nodes.h"
#include "parser/cypher_parser.h"
#include "utils/builtins.h"
#include "utils/json.h"
#include "utils/memutils.h"
#include "names.inc"
#include "binder.h"

typedef struct Output {
    StringInfoData buf;
    bool wire;
} Output;

#define put(s) appendStringInfoString(&o->buf, (s))
#define comma() appendStringInfoChar(&o->buf, ',')
#define boolean(v) put((v) ? "true" : "false")
#define unsupported(what) ereport(ERROR, (errcode(ERRCODE_FEATURE_NOT_SUPPORTED), \
    errmsg("pgadj: unsupported Cypher %s", (what))))

/* Never register private nodes in the backend-wide ExtensibleNode registry. */
ExtensibleNode *
_new_ag_node(Size size, ag_node_tag tag)
{
    ExtensibleNode *n;
    if (tag <= 0 || tag >= lengthof(node_names) || size < sizeof(ExtensibleNode))
        elog(ERROR, "pgadj: invalid parser node");
    n = palloc0(size);
    NodeSetTag(n, T_ExtensibleNode);
    n->extnodename = node_names[tag];
    return n;
}

static void
string(Output *o, const char *name)
{
    if (name)
        escape_json(&o->buf, name);
    else
        put("null");
}

static void
ident(Output *o, const char *s)
{
    if (s) {
        const unsigned char *c = (const unsigned char *)s;
        if (!s[0] || strlen(s) >= NAMEDATALEN || (*c >= '0' && *c <= '9'))
            unsupported("identifier");
        for (; *c; c++)
            if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
                  (*c >= '0' && *c <= '9') || *c == '_' || *c >= 128))
                unsupported("identifier");
    }
    string(o,s);
}

static void
begin(Output *o, const char *tag)
{
    put(o->wire ? "{\"#\":[" : "[");
    if (tag) string(o,tag);
}

static void
end(Output *o)
{
    put(o->wire ? "]}" : "]");
}

static void expr(Output *o, Node *n);

static void
exprs(Output *o, List *list)
{
    ListCell *cell;
    put("[");
    foreach(cell,list) {
        if (cell != list_head(list)) comma();
        expr(o,lfirst(cell));
    }
    put("]");
}

static void
mapping(Output *o, Node *props)
{
    put("{");
    if (props) {
        List *items, *seen = NIL;
        if (!is_ag_node(props,cypher_map)) unsupported("property map");
        items = ((cypher_map *)props)->keyvals;
        if (list_length(items) % 2) elog(ERROR,"incomplete Cypher map");
        for (int i=0;i<list_length(items);i+=2) {
            String *key = list_nth(items,i);
            if (!IsA(key,String)) unsupported("map key");
            if (list_member(seen,key))
                ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg("duplicate map key")));
            if (seen) comma();
            seen = lappend(seen,key);
            ident(o,strVal(key));
            put(":");
            expr(o,list_nth(items,i+1));
        }
    }
    put("}");
}

static void
path(Output *o, cypher_path *p)
{
    ListCell *cell;
    if (!is_ag_node(p,cypher_path)) unsupported("path");
    begin(o,NULL);
    ident(o,p->var_name); comma(); string(o,p->selector); put(",[");
    foreach(cell,p->path) {
        Node *n = lfirst(cell);
        if (cell != list_head(p->path)) comma();
        if (is_ag_node(n,cypher_node)) {
            cypher_node *v = (cypher_node *)n;
            if (v->use_equals) unsupported("node equality pattern");
            begin(o,NULL); ident(o,v->name); put(",[");
            if (v->label) ident(o,v->label);
            put("],"); mapping(o,v->props); put(",null"); end(o);
        } else if (is_ag_node(n,cypher_relationship)) {
            cypher_relationship *r = (cypher_relationship *)n;
            ListCell *l;
            if (r->use_equals) unsupported("relationship equality pattern");
            begin(o,NULL); begin(o,NULL); ident(o,r->name); put(",[");
            foreach(l,r->types) {
                if (l != list_head(r->types)) comma();
                ident(o,strVal(lfirst(l)));
            }
            put("],"); mapping(o,r->props); comma();
            if (r->varlen) {
                A_Indices *a = (A_Indices *)r->varlen;
                if (!IsA(a,A_Indices) || !a->lidx || !IsA(a->lidx,A_Const) ||
                    (a->uidx && !IsA(a->uidx,A_Const))) unsupported("path range");
                begin(o,NULL);
                appendStringInfo(&o->buf,"%d,",intVal(&((A_Const *)a->lidx)->val));
                if (a->uidx)
                    appendStringInfo(&o->buf,"%d",intVal(&((A_Const *)a->uidx)->val));
                else put("null");
                end(o);
            } else put("null");
            end(o); comma();
            string(o,r->dir == CYPHER_REL_DIR_LEFT ? "IN" :
                     r->dir == CYPHER_REL_DIR_RIGHT ? "OUT" : "BOTH");
            end(o);
        } else unsupported("path element");
    }
    put("]"); end(o);
}

static void
operation(Output *o, A_Expr_Kind kind, List *name, Node *lhs, Node *rhs)
{
    const char *op;
    static const char *allowed[] = {"=","<>","<",">","<=",">=","+","-","*","/","%","^","XOR","IN"};
    bool ok = false;
    if ((kind != AEXPR_OP && kind != AEXPR_IN) || !lhs || !rhs ||
        list_length(name) != 1 || !IsA(linitial(name),String)) unsupported("operator");
    op = kind == AEXPR_IN ? "IN" : strVal(linitial(name));
    for (unsigned int i=0; i<lengthof(allowed); i++)
        if (!strcmp(op,allowed[i])) ok=true;
    if (!ok) unsupported("operator");
    begin(o,"op"); comma(); string(o,op); comma(); expr(o,lhs); comma(); expr(o,rhs); end(o);
}

static void
logical(Output *o, BoolExprType kind, List *args)
{
    int len = list_length(args);
    if (len == 0 || len > 256) unsupported("boolean expression width");
    if (kind == NOT_EXPR) {
        begin(o,"not"); comma(); expr(o,linitial(args)); end(o);
        return;
    }
    for (int i=1;i<len;i++) {
        begin(o,"op"); comma(); string(o,kind==AND_EXPR?"AND":"OR"); comma();
    }
    expr(o,linitial(args));
    for (int i=1;i<len;i++) {
        comma(); expr(o,list_nth(args,i)); end(o);
    }
}

static void
function(Output *o, const char *name, bool distinct, bool star, List *args)
{
    char *lower = pstrdup(name);
    for (char *p=lower; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
    begin(o,"fn"); comma(); ident(o,lower); comma(); boolean(distinct); comma();
    if (star) {
        put("["); begin(o,"star"); end(o); put("]");
    } else exprs(o,args);
    end(o);
}

static void
subquery(Output *o, SubLink *s)
{
    Node *n = s->subselect;
    List *pattern;
    if (s->subLinkType == ARRAY_SUBLINK && is_ag_node(n,cypher_list_comprehension)) {
        expr(o,n);
        return;
    }
    if (s->subLinkType != EXISTS_SUBLINK) unsupported("subquery");
    if (is_ag_node(n,cypher_sub_pattern)) pattern = ((cypher_sub_pattern *)n)->pattern;
    else if (is_ag_node(n,cypher_sub_query)) {
        List *q = ((cypher_sub_query *)n)->query;
        cypher_match *m;
        if (list_length(q)!=1 || !is_ag_node(linitial(q),cypher_match))
            unsupported("EXISTS clauses");
        m = linitial(q);
        if (m->optional || m->where) unsupported("EXISTS predicate");
        pattern=m->pattern;
    } else unsupported("subquery expression");
    if (list_length(pattern)!=1) unsupported("EXISTS multiple patterns");
    begin(o,"exists"); comma(); path(o,linitial(pattern)); end(o);
}

static void
constant(Output *o, A_Const *a)
{
    begin(o,"lit"); comma();
    if (a->isnull) put("null");
    else if (IsA(&a->val,Integer)) appendStringInfo(&o->buf,"%d",intVal(&a->val));
    else if (IsA(&a->val,Boolean)) boolean(boolVal(&a->val));
    else if (IsA(&a->val,String)) string(o,strVal(&a->val));
    else if (IsA(&a->val,Float)) {
        const char *s = castNode(Float,&a->val)->fval;
        /* Validate text before including the numeric token in the wire format. */
        if (!*s || strspn(s,"0123456789.eE+-") != strlen(s)) unsupported("number");
        if (*s=='.') put("0");
        put(s);
        if (s[strlen(s)-1]=='.') put("0");
    } else unsupported("constant");
    end(o);
}


static void
expr(Output *o, Node *n)
{
    check_stack_depth();
    if (o->buf.len > (1<<21))
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("Cypher IR exceeds 2 MiB")));
    if (!n) { put("null"); return; }
    if (IsA(n,A_Const)) constant(o,(A_Const *)n);
    else if (IsA(n,ColumnRef)) {
        List *fields=((ColumnRef *)n)->fields;
        if (list_length(fields)!=1 || !IsA(linitial(fields),String)) unsupported("column reference");
        begin(o,"v"); comma(); ident(o,strVal(linitial(fields))); end(o);
    } else if (IsA(n,A_Indirection)) {
        A_Indirection *a=(A_Indirection *)n;
        ListCell *l;
        if (list_length(a->indirection)>128) unsupported("indirection depth");
        for (int i=list_length(a->indirection)-1;i>=0;i--) {
            begin(o,IsA(list_nth(a->indirection,i),String)?"prop":"idx"); comma();
        }
        expr(o,a->arg);
        foreach(l,a->indirection) {
            Node *field=lfirst(l);
            comma();
            if (IsA(field,String)) ident(o,strVal(field));
            else if (IsA(field,A_Indices) && !((A_Indices *)field)->is_slice)
                expr(o,((A_Indices *)field)->uidx);
            else unsupported("slice");
            end(o);
        }
    } else if (IsA(n,A_Expr)) {
        A_Expr *a=(A_Expr *)n;
        operation(o,a->kind,a->name,a->lexpr,a->rexpr);
    } else if (is_ag_node(n,cypher_comparison_aexpr)) {
        cypher_comparison_aexpr *a=(cypher_comparison_aexpr *)n;
        operation(o,a->kind,a->name,a->lexpr,a->rexpr);
    } else if (IsA(n,BoolExpr)) {
        BoolExpr *b=(BoolExpr *)n;
        logical(o,b->boolop,b->args);
    } else if (is_ag_node(n,cypher_comparison_boolexpr)) {
        cypher_comparison_boolexpr *b=(cypher_comparison_boolexpr *)n;
        logical(o,b->boolop,b->args);
    } else if (IsA(n,NullTest)) {
        NullTest *a=(NullTest *)n;
        begin(o,"isnull"); comma(); expr(o,(Node *)a->arg); comma();
        boolean(a->nulltesttype == IS_NOT_NULL); end(o);
    } else if (IsA(n,FuncCall)) {
        FuncCall *f=(FuncCall *)n;
        if (list_length(f->funcname)!=1 || !IsA(linitial(f->funcname),String))
            unsupported("qualified function");
        function(o,strVal(linitial(f->funcname)),f->agg_distinct,f->agg_star,f->args);
    } else if (IsA(n,CoalesceExpr)) {
        function(o,"coalesce",false,false,((CoalesceExpr *)n)->args);
    } else if (IsA(n,CaseExpr)) {
        CaseExpr *c=(CaseExpr *)n;
        ListCell *l;
        begin(o,"case"); comma(); expr(o,(Node *)c->arg); put(",[");
        foreach(l,c->args) {
            CaseWhen *w=lfirst(l);
            if (l!=list_head(c->args)) comma();
            begin(o,NULL); expr(o,(Node *)w->expr); comma(); expr(o,(Node *)w->result); end(o);
        }
        put("],");
        if (c->defresult) expr(o,(Node *)c->defresult);
        else { begin(o,"lit"); put(",null"); end(o); }
        end(o);
    } else if (IsA(n,SubLink)) subquery(o,(SubLink *)n);
    else if (is_ag_node(n,cypher_param)) {
        begin(o,"param"); comma(); ident(o,((cypher_param *)n)->name); end(o);
    } else if (is_ag_node(n,cypher_list)) {
        begin(o,"list"); comma(); exprs(o,((cypher_list *)n)->elems); end(o);
    } else if (is_ag_node(n,cypher_map)) {
        begin(o,"map"); comma(); mapping(o,n); end(o);
    } else if (is_ag_node(n,cypher_list_comprehension)) {
        cypher_list_comprehension *c=(cypher_list_comprehension *)n;
        if (c->varname) {
            begin(o,"lcomp"); comma(); ident(o,c->varname); comma(); expr(o,c->expr);
        } else {
            begin(o,"pcomp"); comma(); path(o,(cypher_path *)c->expr);
        }
        comma(); expr(o,c->where); comma(); expr(o,c->mapping_expr); end(o);
    } else if (is_ag_node(n,cypher_reduce)) {
        cypher_reduce *r=(cypher_reduce *)n;
        begin(o,"reduce"); comma(); ident(o,r->acc_varname); comma(); expr(o,r->init_expr);
        comma(); ident(o,r->elem_varname); comma(); expr(o,r->list_expr);
        comma(); expr(o,r->body_expr); end(o);
    } else if (is_ag_node(n,cypher_predicate_function)) {
        cypher_predicate_function *p=(cypher_predicate_function *)n;
        static const char *kinds[]={"all","any","none","single"};
        if ((unsigned)p->kind >= lengthof(kinds)) unsupported("predicate");
        begin(o,"predicate"); comma(); string(o,kinds[p->kind]); comma(); ident(o,p->varname);
        comma(); expr(o,p->expr); comma(); expr(o,p->where); end(o);
    } else unsupported("expression");
}

static void
project(Output *o, const char *op, List *items, bool distinct, List *sort,
        Node *skip, Node *limit, Node *where)
{
    ListCell *l;
    begin(o,op); put(",[");
    foreach(l,items) {
        ResTarget *t=lfirst(l);
        char *alias=t->name;
        if (l!=list_head(items)) comma();
        begin(o,NULL); expr(o,t->val); comma();
        if (!alias && IsA(t->val,ColumnRef))
            alias=strVal(linitial(((ColumnRef *)t->val)->fields));
        ident(o,alias); end(o);
    }
    put("],"); boolean(distinct); put(",[");
    foreach(l,sort) {
        SortBy *s=lfirst(l);
        if (l!=list_head(sort)) comma();
        begin(o,NULL); expr(o,s->node); comma();
        string(o,s->sortby_dir==SORTBY_DESC?"DESC":"ASC"); end(o);
    }
    put("],"); expr(o,skip); comma(); expr(o,limit); comma(); expr(o,where); end(o);
}

static void
statement(Output *o, List *clauses)
{
    ListCell *l;
    if (list_length(clauses)<2 || llast(clauses)!=NULL)
        unsupported("utility or empty statement");
    clauses=list_truncate(clauses,list_length(clauses)-1);
    if (!is_ag_node(llast(clauses),cypher_return)) unsupported("non-returning statement");
    put("[");
    foreach(l,clauses) {
        Node *n=lfirst(l);
        CHECK_FOR_INTERRUPTS();
        if (l!=list_head(clauses)) comma();
        if (is_ag_node(n,cypher_match)) {
            cypher_match *m=(cypher_match *)n;
            ListCell *p;
            begin(o,m->optional?"OPTIONAL":"MATCH"); put(",[");
            foreach(p,m->pattern) {
                if (p!=list_head(m->pattern)) comma();
                path(o,lfirst(p));
            }
            put("],"); expr(o,m->where); end(o);
        } else if (is_ag_node(n,cypher_unwind)) {
            ResTarget *t=((cypher_unwind *)n)->target;
            begin(o,"UNWIND"); comma(); expr(o,t->val); comma(); ident(o,t->name); end(o);
        } else if (is_ag_node(n,cypher_with)) {
            cypher_with *w=(cypher_with *)n;
            project(o,"WITH",w->items,w->distinct,w->order_by,w->skip,w->limit,w->where);
        } else if (is_ag_node(n,cypher_return)) {
            cypher_return *r=(cypher_return *)n;
            if (r->op!=SETOP_NONE || r->larg || r->rarg) unsupported("set operation");
            project(o,"RETURN",r->items,r->distinct,r->order_by,r->skip,r->limit,NULL);
        } else unsupported("clause in read-only query");
    }
    put("]");
}

static text *
parse(text *input, bool wire, Jsonb *catalog, Jsonb *params)
{
    MemoryContext parent=CurrentMemoryContext;
    MemoryContext ctx;
    Output out;
    text *result;
    if (VARSIZE_ANY_EXHDR(input)>65536)
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("Cypher exceeds 64 KiB")));
    ctx=AllocSetContextCreate(parent,"pgadj Cypher parser",ALLOCSET_DEFAULT_SIZES);
    MemoryContextSwitchTo(ctx);
    initStringInfo(&out.buf);
    out.wire=wire;
    {
        List *clauses=parse_cypher(text_to_cstring(input));
        if (catalog) appendStringInfoString(&out.buf,"{\"tree\":");
        statement(&out, list_copy(clauses));
        if (catalog) {
            appendStringInfoString(&out.buf,",\"bound\":");
            pgadj_bind_tree(&out.buf,list_truncate(clauses,list_length(clauses)-1),catalog,params);
            appendStringInfoChar(&out.buf,'}');
        }
    }
    MemoryContextSwitchTo(parent);
    result=cstring_to_text_with_len(out.buf.data,out.buf.len);
    MemoryContextDelete(ctx);
    return result;
}

#pragma GCC visibility push(default)
PG_FUNCTION_INFO_V1(pgadj_cypher_ir);
Datum
pgadj_cypher_ir(PG_FUNCTION_ARGS)
{
    PG_RETURN_TEXT_P(parse(PG_GETARG_TEXT_PP(0),true,NULL,NULL));
}

PG_FUNCTION_INFO_V1(pgadj_cypher_ast);
Datum
pgadj_cypher_ast(PG_FUNCTION_ARGS)
{
    text *raw=parse(PG_GETARG_TEXT_PP(0),false,NULL,NULL);
    PG_RETURN_DATUM(DirectFunctionCall1(jsonb_in,CStringGetDatum(text_to_cstring(raw))));
}
PG_FUNCTION_INFO_V1(pgadj_cypher_bind_native);
Datum
pgadj_cypher_bind_native(PG_FUNCTION_ARGS)
{
    PG_RETURN_TEXT_P(parse(PG_GETARG_TEXT_PP(0),PG_GETARG_BOOL(3),
                           PG_GETARG_JSONB_P(1),PG_GETARG_JSONB_P(2)));
}
#pragma GCC visibility pop
