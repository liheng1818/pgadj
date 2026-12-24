/* Costed PG18 path for a single, unparameterized pgadj.bfs_candidates.
 * PostgreSQL still evaluates arguments, initplans, ACLs, quals and projections.
 * Keep the ordinary FunctionScan path, including for unsupported RTE shapes. */
#include "postgres.h"
#include "fmgr.h"
#include "candidate.h"
#include "catalog/dependency.h"
#include "catalog/pg_proc_d.h"
#include "commands/explain.h"
#include "commands/explain_format.h"
#include "commands/extension.h"
#include "executor/executor.h"
#include "nodes/extensible.h"
#include "nodes/makefuncs.h"
#include "nodes/supportnodes.h"
#include "optimizer/optimizer.h"
#include "optimizer/pathnode.h"
#include "optimizer/paths.h"
#include "optimizer/plancat.h"
#include "optimizer/restrictinfo.h"
#include "utils/guc.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/selfuncs.h"

static set_rel_pathlist_hook_type previous_hook;
static bool enable_candidate;
static int estimated_fanout;
typedef struct CandidateState {
    CustomScanState css;
    SetExprState *fn;
    MemoryContext argcontext;
    Tuplestorestate *store;
    TupleTableSlot *tuple;
    CandidateRun run;
} CandidateState;

static void
begin_candidate(CustomScanState *node,EState *estate,int flags)
{
    CandidateState *s=(CandidateState *)node;
    CustomScan *plan=(CustomScan *)node->ss.ps.plan;
    TupleDesc desc=node->ss.ss_ScanTupleSlot->tts_tupleDescriptor;
    Expr *expr=linitial(plan->custom_exprs);
    s->fn=ExecInitTableFunctionResult(expr,node->ss.ps.ps_ExprContext,&node->ss.ps);
    if(!s->fn->funcReturnsSet || !OidIsValid(s->fn->func.fn_oid) || s->fn->func.fn_extra)
        elog(ERROR,"pgadj: invalid candidate function state");
    s->fn->func.fn_extra=&s->run;
    s->argcontext=AllocSetContextCreate(estate->es_query_cxt,
                                       "pgadj candidate arguments",ALLOCSET_DEFAULT_SIZES);
    s->tuple=ExecInitExtraTupleSlot(estate,desc,&TTSOpsMinimalTuple);
}

static TupleTableSlot *
next_candidate(ScanState *scan)
{
    CandidateState *s=(CandidateState *)scan;
    TupleTableSlot *out=scan->ss_ScanTupleSlot;
    if(!s->store){
        s->store=ExecMakeTableFunctionResult(s->fn,scan->ps.ps_ExprContext,
                                            s->argcontext,out->tts_tupleDescriptor,true);
        tuplestore_rescan(s->store);
    }
    if(!tuplestore_gettupleslot(s->store,true,false,s->tuple))
        return ExecClearTuple(out);
    return ExecCopySlot(out,s->tuple);
}

static bool
recheck_candidate(ScanState *scan,TupleTableSlot *slot)
{
    return true;
}
static TupleTableSlot *
exec_candidate(CustomScanState *node)
{
    return ExecScan(&node->ss,next_candidate,recheck_candidate);
}
static void
rescan_candidate(CustomScanState *node)
{
    CandidateState *s=(CandidateState *)node;
    ExecClearTuple(s->tuple);
    if(s->store){
        if(node->ss.ps.chgParam){
            tuplestore_end(s->store);
            s->store=NULL;
            memset(&s->run,0,sizeof(s->run));
        }else tuplestore_rescan(s->store);
    }
    ExecScanReScan(&node->ss);
}
static void
end_candidate(CustomScanState *node)
{
    CandidateState *s=(CandidateState *)node;
    ExecClearTuple(s->tuple);
    if(s->store) tuplestore_end(s->store);
    MemoryContextDelete(s->argcontext);
}
static void
explain_candidate(CustomScanState *node,List *ancestors,ExplainState *es)
{
    CandidateState *s=(CandidateState *)node;
    List *info=((CustomScan *)node->ss.ps.plan)->custom_private;
    ExplainPropertyInteger("Estimated targets",NULL,intVal(linitial(info)),es);
    ExplainPropertyInteger("Estimated frontier",NULL,intVal(lsecond(info)),es);
    ExplainPropertyFloat("Forward cost",NULL,floatVal(lthird(info)),3,es);
    ExplainPropertyFloat("Adaptive cost",NULL,floatVal(lfourth(info)),3,es);
    if(s->store){
        ExplainPropertyText("Traversal",s->run.meet ? "Forward + reverse" : "Forward",es);
        ExplainPropertyUInteger("Last depth",NULL,s->run.depth,es);
        ExplainPropertyUInteger("Frontier",NULL,s->run.frontier,es);
        ExplainPropertyUInteger("Remaining",NULL,s->run.remaining,es);
        ExplainPropertyUInteger("Reverse probes",NULL,s->run.probes,es);
        ExplainPropertyUInteger("Reverse edges",NULL,s->run.edges,es);
        ExplainPropertyUInteger("Reverse hits",NULL,s->run.hits,es);
    }
}

static const CustomExecMethods execution={
    .CustomName="pgadj candidates",
    .BeginCustomScan=begin_candidate,.ExecCustomScan=exec_candidate,
    .EndCustomScan=end_candidate,.ReScanCustomScan=rescan_candidate,
    .ExplainCustomScan=explain_candidate
};
static Node *
create_state(CustomScan *scan)
{
    CandidateState *s=palloc0(sizeof(CandidateState));
    NodeSetTag(&s->css,T_CustomScanState);
    s->css.methods=&execution;
    return (Node *)s;
}
static const CustomScanMethods scanner={
    .CustomName="pgadj candidates",.CreateCustomScanState=create_state
};

static Plan *
plan_candidate(PlannerInfo *root,RelOptInfo *rel,CustomPath *best,List *tlist,
               List *clauses,List *children)
{
    CustomScan *c=makeNode(CustomScan);
    RangeTblEntry *rte=root->simple_rte_array[rel->relid];
    RangeTblFunction *rf=linitial_node(RangeTblFunction,rte->functions);
    c->scan.plan.targetlist=tlist;
    c->scan.plan.qual=extract_actual_clauses(clauses,false);
    c->scan.scanrelid=0;
    c->flags=best->flags;
    c->custom_exprs=list_make1(copyObject(rf->funcexpr));
    c->custom_private=best->custom_private;
    c->custom_scan_tlist=build_physical_tlist(root,rel);
    c->custom_relids=bms_copy(rel->relids);
    c->methods=&scanner;
    return &c->scan.plan;
}
static const CustomPathMethods path_methods={
    .CustomName="pgadj candidates",.PlanCustomPath=plan_candidate
};

/* Estimate only the last frontier, limiting exponential growth. The model
 * charges a page-equivalent premium for dispersed probes. It estimates no
 * edge count by reading the graph during planning. */
static double
frontier(FuncExpr *f)
{
    Node *d=list_nth(f->args,2);
    int depth;
    double width=1;
    if(!IsA(d,Const) || ((Const *)d)->constisnull || ((Const *)d)->consttype!=INT4OID)
        return 0;
    depth=DatumGetInt32(((Const *)d)->constvalue);
    if(depth<2 || depth>64) return 0;
    while(--depth && width<1000000) width*=estimated_fanout;
    return Min(width,1000000.0);
}
static double
targets(PlannerInfo *root,FuncExpr *f)
{
    return clamp_row_est(estimate_array_length(root,list_nth(f->args,5)));
}
PG_FUNCTION_INFO_V1(pgadj_candidate_support);
Datum
pgadj_candidate_support(PG_FUNCTION_ARGS)
{
    Node *req=(Node *)PG_GETARG_POINTER(0);
    if(IsA(req,SupportRequestRows)){
        SupportRequestRows *r=(SupportRequestRows *)req;
        FuncExpr *f=(FuncExpr *)r->node;
        if(r->root && f && IsA(f,FuncExpr) && list_length(f->args)==7){
            Node *a=list_nth(f->args,5);
            /* estimate_array_length returns a planning prior of 10 for an
             * unknown Param. It is useful to price the runtime choice, but
             * isn't an output bound for downstream joins. Keep prorows
             * unless the expression itself determines the array length.
             * The kth layer can contain ties. Never clamp to k. */
            if(!IsA(a,Const) && !(IsA(a,ArrayExpr) && !((ArrayExpr *)a)->multidims))
                PG_RETURN_POINTER(NULL);
            r->rows=targets(r->root,f);
            PG_RETURN_POINTER(r);
        }
    }else if(IsA(req,SupportRequestCost)){
        SupportRequestCost *r=(SupportRequestCost *)req;
        FuncExpr *f=(FuncExpr *)r->node;
        if(f && IsA(f,FuncExpr) && list_length(f->args)==7){
            r->startup=cpu_operator_cost*(50.0+frontier(f));
            r->per_tuple=0;
            PG_RETURN_POINTER(r);
        }
    }
    PG_RETURN_POINTER(NULL);
}

static void
candidate_paths(PlannerInfo *root,RelOptInfo *rel,Index idx,RangeTblEntry *rte)
{
    RangeTblFunction *rf;
    FuncExpr *fn;
    Oid ext;
    Path *base;
    CustomPath *alt;
    double forward,back,delta,n;
    char *name;

    if(previous_hook) previous_hook(root,rel,idx,rte);
    if(!enable_candidate || rte->rtekind!=RTE_FUNCTION || rte->funcordinality ||
       list_length(rte->functions)!=1 || rte->lateral || rel->lateral_relids ||
       rel->reloptkind!=RELOPT_BASEREL || list_length(rel->pathlist)!=1)
        return;
    rf=linitial_node(RangeTblFunction,rte->functions);
    if(!IsA(rf->funcexpr,FuncExpr)) return;
    fn=(FuncExpr *)rf->funcexpr;
    if(list_length(fn->args)!=7 || !fn->funcretset || !OidIsValid(get_func_support(fn->funcid))) return;
    name=get_func_name(fn->funcid);
    if(!name || strcmp(name,"bfs_candidates")) return;
    ext=get_extension_oid("pgadj",true);
    if(!OidIsValid(ext) || getExtensionOfObject(ProcedureRelationId,fn->funcid)!=ext) return;
    base=linitial(rel->pathlist);
    if(base->pathtype!=T_FunctionScan || base->param_info || base->pathkeys ||
       contain_volatile_functions((Node *)fn->args)) return;
    forward=frontier(fn);
    if(!forward) return;
    n=targets(root,fn);
    back=4.0*n+8.0;
    delta=(back-forward)*cpu_operator_cost;
    alt=makeNode(CustomPath);
    alt->path.pathtype=T_CustomScan;
    alt->path.parent=rel;
    alt->path.pathtarget=rel->reltarget;
    alt->path.rows=base->rows;
    alt->path.disabled_nodes=base->disabled_nodes;
    alt->path.startup_cost=Max(0.0,base->startup_cost+delta);
    alt->path.total_cost=alt->path.startup_cost+(base->total_cost-base->startup_cost);
    alt->flags=CUSTOMPATH_SUPPORT_PROJECTION;
    alt->custom_private=list_make4(makeInteger((int)Min(n,1000000000.0)),makeInteger((int)forward),
                     makeFloat(psprintf("%.8f",base->total_cost)),makeFloat(psprintf("%.8f",alt->path.total_cost)));
    alt->methods=&path_methods;
    add_path(rel,&alt->path);
}

void
pgadj_candidate_init(void)
{
    DefineCustomBoolVariable("pgadj.enable_candidate_path","Consider an adaptive candidate path.",
                             NULL,&enable_candidate,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomIntVariable("pgadj.candidate_fanout","Planning prior for eligible expansion fanout.",
                            NULL,&estimated_fanout,16,1,10000,PGC_USERSET,0,NULL,NULL,NULL);
    RegisterCustomScanMethods(&scanner);
    previous_hook=set_rel_pathlist_hook;
    set_rel_pathlist_hook=candidate_paths;
}
