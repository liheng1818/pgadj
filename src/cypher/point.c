/*
 * pgadj J5. The post-analysis RTE conversion follows Apache AGE
 * cypher_analyze.c (2c8be68). See LICENSE and NOTICE in this directory.
 * The result contains only ordinary PG nodes, never parser-private pointers.
 */
#include "postgres.h"
#include "miscadmin.h"
#include "expand.h"
#include "parser/parse_clause.h"
#include "parser/parse_agg.h"
#include "utils/fmgrprotos.h"
#include "catalog/pg_trigger.h"
#include "access/xact.h"
#include "access/table.h"
#include "access/genam.h"
#include "catalog/pg_am_d.h"
#include "catalog/pg_opfamily_d.h"
#include "access/tableam.h"
#include "catalog/dependency.h"
#include "catalog/namespace.h"
#include "catalog/pg_collation_d.h"
#include "catalog/pg_proc_d.h"
#include "catalog/pg_type_d.h"
#include "commands/extension.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "parser/analyze.h"
#include "parser/parse_collate.h"
#include "parser/parse_func.h"
#include "parser/parse_node.h"
#include "parser/parse_oper.h"
#include "parser/parse_relation.h"
#include "parser/cypher_parser.h"
#include "parser/cypher_transform_entity.h"
#include "utils/array.h"
#include "utils/builtins.h"
#include "utils/datum.h"
#include "utils/fmgroids.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/snapmgr.h"

#define invalid(...) ereport(ERROR,(errcode(ERRCODE_INVALID_PARAMETER_VALUE),errmsg(__VA_ARGS__)))
#define require(c,...) do { if (!(c)) invalid(__VA_ARGS__); } while (0)
#define unsupported(s) ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED), \
                                      errmsg("pgadj native point: %s",s)))

typedef struct Point
{
    cypher_parsestate *scope;
    ParseNamespaceItem *ns;
    Oid heap,edges;
    int64 revision, generation;
    ArrayType *labels;
    char *key;
    int count;
    char **props;
    char **columns;
    Node *argument;
    char *used;
    bool keyed;
} Point;

static post_parse_analyze_hook_type previous;
void pgadj_point_init(void);

static void
admin_only(void)
{
    if (!superuser())
        ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                       errmsg("pgadj native point requires a graph administrator")));
}

/* Only extension-owned catalog tables are opened by name. All data
 * relations are subsequently opened by OID, independent of search_path. */
static Relation
catalog_open(const char *name)
{
    Oid ns=get_namespace_oid("pgadj",false);
    Oid oid=get_relname_relid(name,ns);
    require(OidIsValid(oid) &&
            getExtensionOfObject(RelationRelationId,oid)==get_extension_oid("pgadj",false),
            "pgadj: missing catalog %s",name);
    return table_open(oid,AccessShareLock);
}

static AttrNumber
field(Relation rel,const char *name)
{
    AttrNumber att=get_attnum(RelationGetRelid(rel),name);
    require(att>0,"pgadj: missing catalog attribute %s",name);
    return att;
}

static Datum
read_field(Relation rel,TupleTableSlot *slot,const char *name,Oid type)
{
    AttrNumber att=field(rel,name);
    Form_pg_attribute a=TupleDescAttr(RelationGetDescr(rel),att-1);
    bool isnull;
    Datum d=slot_getattr(slot,att,&isnull);
    require(!isnull && a->atttypid==type,"pgadj: invalid catalog attribute %s",name);
    return datumCopy(d,a->attbyval,a->attlen);
}

static void
text_key(ScanKey key,Relation rel,const char *attr,Datum value)
{
    ScanKeyInit(key,field(rel,attr),BTEqualStrategyNumber,F_TEXTEQ,value);
    key->sk_collation=C_COLLATION_OID;
}

static char **
names(ArrayType *arr,int *count)
{
    Datum *items;
    bool *nulls;
    char **values;
    deconstruct_array(arr,TEXTOID,-1,false,TYPALIGN_INT,&items,&nulls,count);
    require(*count>0 && *count<=MaxHeapAttributeNumber,"pgadj: invalid model size");
    values=palloc(sizeof(char *)*(*count));
    for (int i=0;i<*count;i++) {
        require(!nulls[i],"pgadj: NULL column mapping");
        values[i]=TextDatumGetCString(items[i]);
        require(*values[i] && strlen(values[i])<NAMEDATALEN,"pgadj: invalid column mapping");
    }
    return values;
}

static void
load_model(Point *p,Datum graph,const char *label)
{
    ScanKeyData keys[2];
    Relation rel=catalog_open("registry");
    TupleTableSlot *slot=table_slot_create(rel,NULL);
    TableScanDesc scan;
    int ncols;

    text_key(&keys[0],rel,"name",graph);
    scan=table_beginscan(rel,GetActiveSnapshot(),1,keys);
    require(table_scan_getnextslot(scan,ForwardScanDirection,slot),"pgadj: unregistered graph");
    require(DatumGetInt32(read_field(rel,slot,"layout",INT4OID))>0,
            "pgadj: expected a built graph");
    p->generation=DatumGetInt64(read_field(rel,slot,"generation",INT8OID));
    p->heap=DatumGetObjectId(read_field(rel,slot,"v",OIDOID));
    p->edges=DatumGetObjectId(read_field(rel,slot,"e",OIDOID));
    ExecDropSingleTupleTableSlot(slot);
    table_endscan(scan);
    table_close(rel,NoLock);

    rel=catalog_open("vertex_model");
    slot=table_slot_create(rel,NULL);
    text_key(&keys[0],rel,"graph_name",graph);
    text_key(&keys[1],rel,"label",CStringGetTextDatum(label));
    scan=table_beginscan(rel,GetActiveSnapshot(),2,keys);
    require(table_scan_getnextslot(scan,ForwardScanDirection,slot),"pgadj: unknown label %s",label);
    p->revision=DatumGetInt64(read_field(rel,slot,"model_id",INT8OID));
    p->labels=DatumGetArrayTypeP(read_field(rel,slot,"label_ids",INT4ARRAYOID));
    p->key=TextDatumGetCString(read_field(rel,slot,"key_name",TEXTOID));
    p->props=names(DatumGetArrayTypeP(read_field(rel,slot,"properties",TEXTARRAYOID)),&p->count);
    p->columns=names(DatumGetArrayTypeP(read_field(rel,slot,"columns_",TEXTARRAYOID)),&ncols);
    require(p->count==ncols,"pgadj: invalid model");
    for (int i=0;i<p->count;i++)
        for (int j=0;j<i;j++)
            require(strcmp(p->props[i],p->props[j]),"pgadj: duplicate property %s",p->props[i]);
    ExecDropSingleTupleTableSlot(slot);
    table_endscan(scan);
    table_close(rel,NoLock);
}

/* STABLE, variable-free qual: the executor checks once, not per vertex.
 * FK cascade removes model identity during graph replacement. */
#pragma GCC visibility push(default)
static Datum
check_model(FunctionCallInfo fcinfo,const char *catalog)
{
    ScanKeyData key;
    Relation rel;
    TupleTableSlot *slot;
    TableScanDesc scan;
    bool valid;
    admin_only();
    rel=catalog_open(catalog);
    slot=table_slot_create(rel,NULL);
    ScanKeyInit(&key,field(rel,"model_id"),BTEqualStrategyNumber,F_INT8EQ,PG_GETARG_DATUM(0));
    scan=table_beginscan(rel,GetActiveSnapshot(),1,&key);
    valid=table_scan_getnextslot(scan,ForwardScanDirection,slot);
    ExecDropSingleTupleTableSlot(slot);
    table_endscan(scan);
    table_close(rel,NoLock);
    if (!valid)
        ereport(ERROR,(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
                       errmsg("pgadj: stale graph model, prepare the query again")));
    PG_RETURN_BOOL(true);
}

PG_FUNCTION_INFO_V1(pgadj_check_model);
Datum pgadj_check_model(PG_FUNCTION_ARGS) {return check_model(fcinfo,"vertex_model");}
PG_FUNCTION_INFO_V1(pgadj_check_edge_model);
Datum pgadj_check_edge_model(PG_FUNCTION_ARGS) {return check_model(fcinfo,"edge_model");}

/* A marker must be rewritten before planning. Never fall back to SPI. */
PG_FUNCTION_INFO_V1(pgadj_native_marker);
Datum
pgadj_native_marker(PG_FUNCTION_ARGS)
{
    ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                   errmsg("pgadj.cypher_native requires a FROM item and an active pgadj hook"),
                   errhint("LOAD 'pgadj' before parsing the query, or preload pgadj for the session.")));
    PG_RETURN_NULL();
}
#pragma GCC visibility pop

static Var *
column(Point *p,const char *name)
{
    Node *n=scanNSItemForColumn(&p->scope->pstate,p->ns,0,name,-1);
    require(n && IsA(n,Var) && ((Var *)n)->varattno>0,"pgadj: unknown vertex column %s",name);
    return (Var *)n;
}

static Var *
property(Point *p,const char *key)
{
    for (int i=0;i<p->count;i++)
        if (!strcmp(p->props[i],key)) {
            Var *v=column(p,p->columns[i]);
            require(v->vartype==INT8OID || v->vartype==INT4OID || v->vartype==TEXTOID ||
                    v->vartype==BOOLOID,"pgadj: unsupported type for %s",key);
            return v;
        }
    invalid("pgadj: unknown vertex property %s",key);
    return NULL;
}

static char *
prop_name(Point *p,Node *n)
{
    A_Indirection *a;
    ColumnRef *c;
    char *name;
    require(n && IsA(n,A_Indirection),"pgadj: expected vertex.property");
    a=(A_Indirection *)n;
    require(a->arg && IsA(a->arg,ColumnRef) && list_length(a->indirection)==1 &&
            IsA(linitial(a->indirection),String),"pgadj: invalid property reference");
    c=(ColumnRef *)a->arg;
    require(list_length(c->fields)==1 && IsA(linitial(c->fields),String),"pgadj: invalid variable");
    name=strVal(linitial(c->fields));
    require(find_transform_entity(p->scope,name,ENT_VERTEX),"pgadj: unbound vertex %s",name);
    return strVal(linitial(a->indirection));
}

static Const *
int8_const(int64 v)
{
    return makeConst(INT8OID,-1,InvalidOid,sizeof(int64),Int64GetDatum(v),false,FLOAT8PASSBYVAL);
}

static Node *
argument(Point *p,Node *n)
{
    A_Const *a;
    require(n,"pgadj: missing lookup argument");
    if (is_ag_node(n,cypher_param)) {
        char *key=((cypher_param *)n)->name;
        require(p->argument,"pgadj: missing parameter $%s",key);
        require(!p->used || !strcmp(p->used,key),"pgadj: expected one distinct parameter");
        p->used=key;
        return copyObject(p->argument);
    }
    require(IsA(n,A_Const),"pgadj: expected a constant or parameter");
    a=(A_Const *)n;
    if (a->isnull) return NULL;
    if (IsA(&a->val,Integer)) return (Node *)int8_const(intVal(&a->val));
    if (IsA(&a->val,Float)) return (Node *)int8_const(pg_strtoint64(castNode(Float,&a->val)->fval));
    if (IsA(&a->val,String))
        return (Node *)makeConst(TEXTOID,-1,DEFAULT_COLLATION_OID,-1,
                                 CStringGetTextDatum(strVal(&a->val)),false,false);
    if (IsA(&a->val,Boolean))
        return (Node *)makeBoolConst(boolVal(&a->val),false);
    unsupported("expected an integer, text or boolean");
    return NULL;
}


static List *
equals_operator(void)
{
    return list_make2(makeString("pg_catalog"),makeString("="));
}

static bool
integer_type(Oid type)
{
    return type==INT4OID || type==INT8OID;
}

static Expr *
comparison(Point *p,const char *key,Node *raw)
{
    Var *var=property(p,key);
    Node *rhs=argument(p,raw);
    if (!rhs) rhs=(Node *)makeNullConst(var->vartype,-1,var->varcollid);
    require(var->vartype==exprType(rhs) ||
            (integer_type(var->vartype) && integer_type(exprType(rhs))),
            "pgadj: incompatible type for property %s",key);
    if (!strcmp(key,p->key)) p->keyed=true;
    return make_op(&p->scope->pstate,equals_operator(),(Node *)var,rhs,NULL,-1);
}

static Expr *
where_clause(Point *p,Node *n)
{
    A_Expr_Kind kind;
    List *op;
    Node *left,*right;
    check_stack_depth();
    if (IsA(n,BoolExpr) && ((BoolExpr *)n)->boolop==AND_EXPR) {
        List *args=NIL;
        ListCell *lc;
        foreach(lc,((BoolExpr *)n)->args)
            args=lappend(args,where_clause(p,lfirst(lc)));
        return makeBoolExpr(AND_EXPR,args,-1);
    }
    if (IsA(n,A_Expr)) {
        A_Expr *a=(A_Expr *)n;
        kind=a->kind; op=a->name; left=a->lexpr; right=a->rexpr;
    } else if (is_ag_node(n,cypher_comparison_aexpr)) {
        cypher_comparison_aexpr *a=(cypher_comparison_aexpr *)n;
        kind=a->kind; op=a->name; left=a->lexpr; right=a->rexpr;
    } else {
        unsupported("WHERE requires property equality or AND");
        return NULL;
    }
    require(kind==AEXPR_OP && list_length(op)==1 && IsA(linitial(op),String) &&
            !strcmp(strVal(linitial(op)),"=") && left && right,"pgadj: expected equality");
    if (IsA(left,A_Indirection)) return comparison(p,prop_name(p,left),right);
    return comparison(p,prop_name(p,right),left);
}

static Expr *
projection(Point *p,Node *n)
{
    CoalesceExpr *out;
    List *args;
    ListCell *lc;
    check_stack_depth();
    if (IsA(n,A_Indirection)) return (Expr *)property(p,prop_name(p,n));
    if (IsA(n,CoalesceExpr))
        args=((CoalesceExpr *)n)->args;
    else if (IsA(n,FuncCall)) {
        FuncCall *f=(FuncCall *)n;
        require(list_length(f->funcname)==1 && IsA(linitial(f->funcname),String) &&
                !pg_strcasecmp(strVal(linitial(f->funcname)),"coalesce") &&
                !f->agg_distinct && !f->agg_star,"pgadj: unsupported point function");
        args=f->args;
    } else {
        unsupported("RETURN supports properties and coalesce");
        return NULL;
    }
    require(args,"pgadj: coalesce requires arguments");
    out=makeNode(CoalesceExpr);
    out->location=-1;
    foreach(lc,args) {
        Expr *e=projection(p,lfirst(lc));
        if (out->args==NIL) out->coalescetype=exprType((Node *)e);
        require(exprType((Node *)e)==out->coalescetype,"pgadj: incompatible coalesce arguments");
        out->args=lappend(out->args,e);
    }
    return (Expr *)out;
}

static List *
conditions(Point *p,cypher_node *v,cypher_match *m)
{
    Oid argtype=INT8OID;
    Oid checkfn=LookupFuncName(list_make2(makeString("pgadj"),makeString("_check_model")),
                               1,&argtype,false);
    List *quals=list_make1(makeFuncExpr(checkfn,BOOLOID,list_make1(int8_const(p->revision)),
                                        InvalidOid,InvalidOid,COERCE_EXPLICIT_CALL));
    Node *col=(Node *)column(p,"label_id");
    if (ArrayGetNItems(ARR_NDIM(p->labels),ARR_DIMS(p->labels))==1) {
        int32 id;
        memcpy(&id,ARR_DATA_PTR(p->labels),sizeof(id));
        quals=lappend(quals,make_op(&p->scope->pstate,equals_operator(),col,
                      (Node *)makeConst(INT4OID,-1,InvalidOid,sizeof(int32),Int32GetDatum(id),false,true),
                      NULL,-1));
    } else {
        Const *ids=makeConst(INT4ARRAYOID,-1,InvalidOid,-1,PointerGetDatum(p->labels),false,false);
        quals=lappend(quals,make_scalar_array_op(&p->scope->pstate,equals_operator(),true,
                                                col,(Node *)ids,-1));
    }
    if (v->props) {
        List *items,*seen=NIL;
        require(is_ag_node(v->props,cypher_map),"pgadj: expected a property map");
        items=((cypher_map *)v->props)->keyvals;
        require(list_length(items)%2==0,"pgadj: invalid property map");
        for (int i=0;i<list_length(items);i+=2) {
            Node *k=list_nth(items,i);
            require(IsA(k,String) && !list_member(seen,k),"pgadj: duplicate or invalid property");
            seen=lappend(seen,k);
            quals=lappend(quals,comparison(p,strVal(k),list_nth(items,i+1)));
        }
    }
    if (m->where) quals=lappend(quals,where_clause(p,m->where));
    require(p->keyed,"pgadj: point query requires equality on %s",p->key);
    require(!p->argument || p->used,"pgadj: unused point argument");
    return quals;
}

/* PostgreSQL represents 101::bigint as an int4-to-int8 FuncExpr.
 * Allow only the built-in widening cast on a constant or external Param.
 * Copying arbitrary expressions across a query boundary would change their
 * evaluation context or duplicate volatile calls. */
static bool
valid_argument(Node *arg)
{
    Oid type=exprType(arg);
    if (IsA(arg,FuncExpr)) {
        FuncExpr *f=(FuncExpr *)arg;
        if (f->funcid!=F_INT8_INT4 || list_length(f->args)!=1) return false;
        arg=linitial(f->args);
    }
    return (IsA(arg,Const) || (IsA(arg,Param) && ((Param *)arg)->paramkind==PARAM_EXTERN)) &&
           (integer_type(type) || type==TEXTOID || type==BOOLOID);
}

#include "expand.inc"

static Query *
point_query(FuncExpr *call,RangeTblFunction *rtf)
{
    Point ctx={0};
    Point *p=&ctx;
    Const *g,*textarg;
    List *clauses,*quals,*seen=NIL;
    ListCell *lc;
    cypher_match *m;
    cypher_return *ret;
    cypher_path *path;
    cypher_node *v;
    Relation rel;
    ParseState *state;
    Query *q=makeNode(Query);
    int i=0;

    admin_only();
    require(list_length(call->args)==2 || list_length(call->args)==3,"pgadj: invalid arguments");
    g=linitial(call->args);
    textarg=lsecond(call->args);
    require(IsA(g,Const) && IsA(textarg,Const) && !g->constisnull && !textarg->constisnull &&
            g->consttype==TEXTOID && textarg->consttype==TEXTOID,
            "pgadj: graph and Cypher must be non-null text constants");
    if (list_length(call->args)==3) {
        Node *arg=lthird(call->args);
        require(valid_argument(arg),
                "pgadj: bind a typed scalar constant or external parameter");
        p->argument=arg;
    }
    require(VARSIZE_ANY_EXHDR(DatumGetTextPP(textarg->constvalue))<=65536,"Cypher exceeds 64 KiB");
    clauses=parse_cypher(TextDatumGetCString(textarg->constvalue));
    if (has_expand(clauses))
        return expand_query(p,g->constvalue,clauses,rtf);
    if (list_length(clauses)!=3 || llast(clauses)!=NULL ||
        !is_ag_node(linitial(clauses),cypher_match) || !is_ag_node(lsecond(clauses),cypher_return))
        unsupported("expected MATCH and RETURN");
    m=linitial(clauses);
    ret=lsecond(clauses);
    if (m->optional || list_length(m->pattern)!=1 || !is_ag_node(linitial(m->pattern),cypher_path) ||
        ret->op!=SETOP_NONE || ret->larg || ret->rarg || ret->distinct || ret->limit ||
        ret->skip || ret->order_by || !ret->items)
        unsupported("expected one required point and a simple projection");
    path=linitial(m->pattern);
    if (path->selector || path->var_name || list_length(path->path)!=1 ||
        !is_ag_node(linitial(path->path),cypher_node))
        unsupported("relationships and named paths are outside the point subset");
    v=linitial(path->path);
    require(v->name && v->label && !v->second_label && !v->use_equals,"pgadj: expected (variable:Label)");
    require(list_length(ret->items)==rtf->funccolcount,"pgadj: output column count mismatch");

    p->scope=make_cypher_parsestate(NULL);
    state=&p->scope->pstate;
    p->scope->entities=list_make1(make_transform_entity(p->scope,ENT_VERTEX,(Node *)v,NULL));
    load_model(p,g->constvalue,v->label);
    rel=table_open(p->heap,AccessShareLock);
    require(rel->rd_rel->relkind==RELKIND_RELATION && !rel->rd_rel->relrowsecurity &&
            !rel->rd_rel->relispartition,"pgadj: expected a frozen vertex heap");
    p->ns=addRangeTableEntryForRelation(state,rel,AccessShareLock,makeAlias(v->name,NIL),false,true);
    addNSItemToQuery(state,p->ns,true,true,true);
    quals=conditions(p,v,m);
    q->commandType=CMD_SELECT;
    q->querySource=QSRC_ORIGINAL;
    q->canSetTag=true;
    q->rtable=state->p_rtable;
    q->rteperminfos=state->p_rteperminfos;
    q->jointree=makeFromExpr(state->p_joinlist,(Node *)makeBoolExpr(AND_EXPR,quals,-1));
    foreach(lc,ret->items) {
        ResTarget *t=lfirst(lc);
        Expr *e=projection(p,t->val);
        char *name=t->name;
        String *key;
        if (!name) name=IsA(t->val,A_Indirection)?prop_name(p,t->val):psprintf("c%d",i);
        key=makeString(name);
        require(!list_member(seen,key),"pgadj: duplicate output alias %s",name);
        seen=lappend(seen,key);
        if (exprType((Node *)e)!=list_nth_oid(rtf->funccoltypes,i) ||
            exprTypmod((Node *)e)!=list_nth_int(rtf->funccoltypmods,i))
            ereport(ERROR,(errcode(ERRCODE_DATATYPE_MISMATCH),
                           errmsg("pgadj: wrong type for output column %d",i+1)));
        i++;
        q->targetList=lappend(q->targetList,makeTargetEntry(e,i,pstrdup(name),false));
    }
    assign_query_collations(state,q);
    i=0;
    foreach(lc,q->targetList) {
        TargetEntry *t=lfirst(lc);
        require(exprCollation((Node *)t->expr)==list_nth_oid(rtf->funccolcollations,i),
                "pgadj: output column %d collation mismatch",i+1);
        i++;
    }
    table_close(rel,NoLock);
    free_cypher_parsestate(p->scope);
    return q;
}

/* Match the extension member, never just the spelling of a user function. */
static bool
is_marker(Oid func)
{
    const char *name=get_func_name(func);
    Oid ext;
    if (!name || strcmp(name,"cypher_native")) return false;
    ext=get_extension_oid("pgadj",true);
    return OidIsValid(ext) && get_func_namespace(func)==get_namespace_oid("pgadj",true) &&
           getExtensionOfObject(ProcedureRelationId,func)==ext;
}

static bool
rewrite(Node *node,void *unused)
{
    if (!node) return false;
    check_stack_depth();
    if (IsA(node,Query))
        return query_tree_walker((Query *)node,rewrite,unused,QTW_EXAMINE_RTES_BEFORE);
    if (IsA(node,RangeTblEntry)) {
        RangeTblEntry *rte=(RangeTblEntry *)node;
        ListCell *lc;
        if (rte->rtekind!=RTE_FUNCTION) return false;
        foreach(lc,rte->functions) {
            RangeTblFunction *rtf=lfirst(lc);
            FuncExpr *f;
            if (!IsA(rtf->funcexpr,FuncExpr)) continue;
            f=(FuncExpr *)rtf->funcexpr;
            if (list_length(f->args)==6 || !is_marker(f->funcid)) continue;
            if (list_length(rte->functions)!=1 || rte->funcordinality)
                unsupported("ROWS FROM lists and ordinality are not supported");
            rte->subquery=point_query(f,rtf);
            rte->rtekind=RTE_SUBQUERY;
            rte->functions=NIL;
            return false;
        }
        return false;
    }
    return expression_tree_walker(node,rewrite,unused);
}

static void
native_analyze(ParseState *ps,Query *query,JumbleState *jstate)
{
    if (previous) previous(ps,query,jstate);
    if (query->commandType!=CMD_UTILITY && (query->rtable || query->hasSubLinks || query->cteList))
        rewrite((Node *)query,NULL);
}

void
pgadj_point_init(void)
{
    previous=post_parse_analyze_hook;
    post_parse_analyze_hook=native_analyze;
}
#include "gx_program.inc"
