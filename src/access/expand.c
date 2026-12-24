#include "postgres.h"
#include "fmgr.h"
#include "expand.h"
#include "catalog/dependency.h"
#include "catalog/pg_proc_d.h"
#include "commands/explain.h"
#include "commands/explain_format.h"
#include "commands/extension.h"
#include "executor/executor.h"
#include "nodes/extensible.h"
#include "nodes/makefuncs.h"
#include "optimizer/optimizer.h"
#include "optimizer/pathnode.h"
#include "optimizer/paths.h"
#include "optimizer/plancat.h"
#include "optimizer/restrictinfo.h"
#include "utils/guc.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/selfuncs.h"
#include "miscadmin.h"
#include "utils/syscache.h"
#include "catalog/pg_class.h"
#include "access/htup_details.h"

PG_FUNCTION_INFO_V1(pgadj_expand_marker);
Datum
pgadj_expand_marker(PG_FUNCTION_ARGS)
{
    elog(ERROR,"pgadj: unplanned GraphExpand marker");
    PG_RETURN_NULL();
}

static set_rel_pathlist_hook_type prior;
typedef struct {
    CustomScanState css;
    ExprState *seed;
    MemoryContext ctx;
    GraphCursor *cursor;
    ExpandSpec spec;
    ExpandStats stats;
    int mode;
    bool done;
} State;

static void
unpack(Const *payload, ExpandSpec *spec)
{
    bytea *b;
    if(payload->consttype!=BYTEAOID || payload->constisnull)
        elog(ERROR,"pgadj: invalid expand plan");
    b=DatumGetByteaPP(payload->constvalue);
    if(VARSIZE_ANY_EXHDR(b)!=sizeof(*spec))
        elog(ERROR,"pgadj: incorrect expand descriptor size");
    memcpy(spec,VARDATA_ANY(b),sizeof(*spec));
    if(spec->version!=EXPAND_VERSION || spec->lo<1 || spec->hi>EXPAND_LIMIT ||
       spec->lo>spec->hi || (spec->steps!=1 && spec->steps!=spec->hi) ||
       spec->ncols<1 || spec->ncols>EXPAND_COLS)
        elog(ERROR,"pgadj: invalid expand descriptor");
}

static void
begin(CustomScanState *node,EState *estate,int flags)
{
    State *s=(State *)node;
    CustomScan *plan=(CustomScan *)node->ss.ps.plan;
    s->ctx=AllocSetContextCreate(estate->es_query_cxt,"pgadj GraphExpand",ALLOCSET_DEFAULT_SIZES);
    s->mode=intVal(lsecond(plan->custom_private));
    unpack(linitial_node(Const,plan->custom_private),&s->spec);
    s->seed=ExecInitExpr(linitial(plan->custom_exprs),&node->ss.ps);
}

static TupleTableSlot *
pull(ScanState *scan)
{
    State *s=(State *)scan;
    TupleTableSlot *out=ExecClearTuple(scan->ss_ScanTupleSlot);
    MemoryContext old;
    if(s->done) return out;
    old=MemoryContextSwitchTo(s->ctx);
    if(!s->cursor){
        bool z;
        Datum key=ExecEvalExpr(s->seed,scan->ps.ps_ExprContext,&z);
        if(!z) s->cursor=pgadj_expand_begin(&s->spec,DatumGetInt64(key),s->mode,&s->stats);
    }
    s->done=!s->cursor || !pgadj_expand_pull(s->cursor,out);
    MemoryContextSwitchTo(old);
    return s->done ? out : ExecStoreVirtualTuple(out);
}

static bool check(ScanState *scan,TupleTableSlot *slot){return true;}
static TupleTableSlot *run(CustomScanState *node){return ExecScan(&node->ss,pull,check);}
static void finish(CustomScanState *node){
    State *s=(State *)node;
    ExecClearTuple(node->ss.ss_ScanTupleSlot);
    if(s->cursor){pgadj_expand_end(s->cursor);s->cursor=NULL;}
    s->done=false;
    MemoryContextReset(s->ctx);
}
static void rescan(CustomScanState *node){finish(node);ExecScanReScan(&node->ss);}
static void explain(CustomScanState *node,List *ancestors,ExplainState *es){
    State *s=(State *)node;
    ExplainPropertyText("Traversal",s->spec.reach?"Distinct BFS":"Relationship trail",es);
    ExplainPropertyInteger("Min hops",NULL,s->spec.lo,es);
    ExplainPropertyInteger("Max hops",NULL,s->spec.hi,es);
    ExplainPropertyInteger("Type steps",NULL,s->spec.steps,es);
    if(s->spec.reach) ExplainPropertyBool("Unique seed",s->spec.unique_seed,es);
    if(s->spec.reach) ExplainPropertyText("Initial frontier",s->mode==3?"VID order":"FIFO",es);
    if(es->analyze){
#define METRIC(name,key) ExplainPropertyUInteger(name,NULL,s->stats.key,es)
        METRIC("Seed scans",opens);
        METRIC("NODE routes",routes);
        METRIC("XD routes",xd);
        METRIC("Dense routes",dense);
        METRIC("Dense leaves",leaves);
        METRIC("Arcs examined",arcs);
        METRIC("Repeated EIDs rejected",rejected);
        METRIC("Ordered frontiers",ordered);
        METRIC("Adjacency batches",batches);
        METRIC("Packed keys",packed);
        METRIC("Rows emitted",rows);
        METRIC("Vertex inline",vertex_inline);
        METRIC("Vertex heap",vertex_heap);
        METRIC("Edge inline",edge_inline);
        METRIC("Edge heap",edge_heap);
#undef METRIC
    }
}

static const CustomExecMethods exec_methods={
    .CustomName="GraphExpand",.BeginCustomScan=begin,.ExecCustomScan=run,
    .EndCustomScan=finish,.ReScanCustomScan=rescan,.ExplainCustomScan=explain
};
static Node *make_state(CustomScan *p){
    State *s=palloc0(sizeof(State));
    NodeSetTag(&s->css,T_CustomScanState);
    s->css.methods=&exec_methods;
    return (Node *)s;
}
static const CustomScanMethods scan_methods={"GraphExpand",make_state};
static Plan *
plan_expand(PlannerInfo *root,RelOptInfo *r,CustomPath *path,List *tl,List *clauses,List *children)
{
    CustomScan *c=makeNode(CustomScan);
    RangeTblFunction *rf=linitial_node(RangeTblFunction,root->simple_rte_array[r->relid]->functions);
    FuncExpr *fn=castNode(FuncExpr,rf->funcexpr);
    c->scan.plan.targetlist=tl;
    c->scan.plan.qual=extract_actual_clauses(clauses,false);
    c->custom_exprs=list_make1(copyObject(linitial(fn->args)));
    c->custom_private=path->custom_private;
    c->custom_scan_tlist=build_physical_tlist(root,r);
    c->custom_relids=bms_copy(r->relids);
    c->flags=path->flags;
    c->methods=&scan_methods;
    return &c->scan.plan;
}
static const CustomPathMethods paths={.CustomName="GraphExpand",.PlanCustomPath=plan_expand};

static double
population(Oid rel,double fallback)
{
    HeapTuple tup=SearchSysCache1(RELOID,ObjectIdGetDatum(rel));
    double count;
    if(!HeapTupleIsValid(tup)) return fallback;
    count=((Form_pg_class) GETSTRUCT(tup))->reltuples;
    ReleaseSysCache(tup);
    return count>0 ? count : fallback;
}

static void
consider(PlannerInfo *root,RelOptInfo *r,Index idx,RangeTblEntry *e)
{
    RangeTblFunction *rf;
    FuncExpr *f;
    Path *base;
    ExpandSpec spec;
    Const *data;
    double n,degree,layer=1,rows=0,work=0;
    Oid ext;
    char *name;
    if(prior) prior(root,r,idx,e);
    if(e->rtekind!=RTE_FUNCTION || e->funcordinality || list_length(e->functions)!=1 ||
       r->reloptkind!=RELOPT_BASEREL || !r->pathlist) return;
    rf=linitial_node(RangeTblFunction,e->functions);
    if(!IsA(rf->funcexpr,FuncExpr)) return;
    f=(FuncExpr*)rf->funcexpr;
    if(!f->funcretset || list_length(f->args)!=3 || f->funcresulttype!=RECORDOID) return;
    name=get_func_name(f->funcid);
    if(!name || strcmp(name,"_expand_seed")) return;
    ext=get_extension_oid("pgadj",true);
    if(!OidIsValid(ext) || getExtensionOfObject(ProcedureRelationId,f->funcid)!=ext) return;
    data=lsecond_node(Const,f->args);
    unpack(data,&spec);
    base=linitial(r->pathlist);
    /* Only a cardinality prior. Actual BFS reprices at frontier barriers. */
    n=population(spec.heap,100000);
    degree=Max(1.,population(spec.edges,n*8)/n);
    for(int i=0;i<spec.hi;i++){
        int k=spec.steps==1?0:i;
        double arcs=Min(1.e15,layer*degree*(spec.step[k].dir==2?2.:1.));
        work+=arcs;
        layer=spec.reach?Min(Max(n-rows,0.),arcs):arcs;
        if(i+1>=spec.lo) rows+=layer;
    }
    rows=r->rows=clamp_row_est(rows);
    if(base->param_info) base->param_info->ppi_rows=rows;
    /* The marker has no SQL implementation. Preserve its lateral dependency. */
    r->pathlist=r->partial_pathlist=NIL;
    for(int mode=1;mode<=(spec.reach && spec.hi>1?3:1);mode+=2){
        CustomPath *p=makeNode(CustomPath);
        p->path.pathtype=T_CustomScan;
        p->path.parent=r;
        p->path.pathtarget=r->reltarget;
        p->path.param_info=base->param_info;
        p->path.rows=rows;
        p->path.disabled_nodes=base->disabled_nodes;
        p->path.startup_cost=.1+(mode==3?.2:0);
        p->path.total_cost=p->path.startup_cost+cpu_tuple_cost*rows+
                cpu_operator_cost*work*(mode==3?.85:1.);
        p->flags=CUSTOMPATH_SUPPORT_PROJECTION;
        p->custom_private=list_make2(copyObject(data),makeInteger(mode));
        p->methods=&paths;
        add_path(r,&p->path);
    }
}

void
pgadj_expand_init(void)
{
    RegisterCustomScanMethods(&scan_methods);
    prior=set_rel_pathlist_hook;
    set_rel_pathlist_hook=consider;
}
