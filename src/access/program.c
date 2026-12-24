#include "postgres.h"
#include "fmgr.h"
#include "program.h"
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
bool pgadj_frontier_paths=true,pgadj_trail_batch=true;
static set_rel_pathlist_hook_type before_program;
typedef struct {
    CustomScanState css;
    ExprState *args[6];
    MemoryContext ctx;
    GInfo info;
    GQuery *q;
    bool done;
} ProgramState;

static void
begin(CustomScanState *node,EState *estate,int flags)
{
    ProgramState *s=(ProgramState *)node;
    CustomScan *plan=(CustomScan *)node->ss.ps.plan;
    s->ctx=AllocSetContextCreate(estate->es_query_cxt,"pgadj Cypher pipeline",ALLOCSET_DEFAULT_SIZES);
    for(int j=0;j<6;j++)
        s->args[j]=ExecInitExpr(list_nth(plan->custom_exprs,j),&node->ss.ps);
}

static TupleTableSlot *
pull(ScanState *scan)
{
    ProgramState *s=(ProgramState *)scan;
    TupleTableSlot *out=ExecClearTuple(scan->ss_ScanTupleSlot);
    MemoryContext old;
    if(s->done) return out;
    old=MemoryContextSwitchTo(s->ctx);
    if(!s->q){
        Datum a[6];
        for(int i=0;i<6;i++){
            bool z;
            a[i]=ExecEvalExpr(s->args[i],scan->ps.ps_ExprContext,&z);
            if(z) ereport(ERROR,(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),errmsg("pgadj: null pipeline input")));
        }
        s->q=gx_execute(a,out->tts_tupleDescriptor,&s->info);
    }
    s->done=!gx_next(s->q,out);
    MemoryContextSwitchTo(old);
    return s->done ? out : ExecStoreVirtualTuple(out);
}
static bool check(ScanState *scan,TupleTableSlot *slot){return true;}
static TupleTableSlot *run(CustomScanState *node){return ExecScan(&node->ss,pull,check);}
static void finish(CustomScanState *node){
    ProgramState *s=(ProgramState *)node;
    ExecClearTuple(node->ss.ss_ScanTupleSlot);
    if(s->q) gx_end(s->q);
    s->q=NULL;
    s->info.ops=NULL;
    s->done=false;
    MemoryContextReset(s->ctx);
}
static void rescan(CustomScanState *node){finish(node);ExecScanReScan(&node->ss);}
static void explain(CustomScanState *node,List *ancestors,ExplainState *es){
    GInfo *s=&((ProgramState *)node)->info;
    ExplainPropertyText("Execution","C / typed slots / GraphExpand",es);
    if(es->analyze){
        ExplainPropertyText("Operators",s->ops?s->ops:"",es);
#define STAT(k,v) ExplainPropertyUInteger(k,NULL,s->v,es)
        STAT("Seed heap rows",seed_rows);
        STAT("Seed text rejects",seed_rejects);
        STAT("Vertex index seeks",index_seeds);
        STAT("Vertex heap scans",heap_scans);
        STAT("NODE routes",storage.routes);
        STAT("XD routes",storage.xd);
        STAT("Dense routes",storage.dense);
        STAT("Dense leaves",storage.leaves);
        STAT("Edges examined",storage.arcs);
        STAT("Vertex inline",storage.vertex_inline);
        STAT("Vertex heap",storage.vertex_heap);
        STAT("Edge inline",storage.edge_inline);
        STAT("Edge heap",storage.edge_heap);
        STAT("Groups",groups);
        STAT("Shortest paths",paths);
        STAT("BFS vertices",visited);
        STAT("BFS starts",searches);
        STAT("BFS reuses",resumes);
        STAT("TopK bypassed projections",pruned);
        STAT("Early predicate rejects",early);
        STAT("Frontier rows",frontier);
        STAT("Sampled sources",adjacency_samples);
        STAT("Estimated forward edges",estimate);
        STAT("Property range rows",range_rows);
        STAT("Property heap fetches",property_fetches);
        STAT("Property matches",range_hits);
        STAT("Ordered stops",range_stops);
        STAT("Budget fallbacks",restarts);
        STAT("Reverse anchors",anchor_count);
        STAT("Reverse input edges",reverse_rows);
        STAT("Set probes",probes);
        STAT("Set matches",hash_hits);
        STAT("Trail batches",batches);
        STAT("Reduced groups",reduced);
        STAT("Results",returned);
#undef STAT
    }
}
static const CustomExecMethods exec_methods={
    .CustomName="GraphExpandPipeline",.BeginCustomScan=begin,.ExecCustomScan=run,
    .EndCustomScan=finish,.ReScanCustomScan=rescan,.ExplainCustomScan=explain
};
static Node *make_state(CustomScan *p){
    ProgramState *s=palloc0(sizeof(*s));
    NodeSetTag(&s->css,T_CustomScanState);
    s->css.methods=&exec_methods;
    return (Node *)s;
}
static const CustomScanMethods scan_methods={"GraphExpandPipeline",make_state};
static Plan *
plan_pipeline(PlannerInfo *root,RelOptInfo *r,CustomPath *path,List *tl,List *clauses,List *children)
{
    CustomScan *c=makeNode(CustomScan);
    RangeTblFunction *rf=linitial_node(RangeTblFunction,root->simple_rte_array[r->relid]->functions);
    FuncExpr *fn=castNode(FuncExpr,rf->funcexpr);
    c->scan.plan.targetlist=tl;
    c->scan.plan.qual=extract_actual_clauses(clauses,false);
    c->custom_exprs=copyObject(fn->args);
    c->custom_scan_tlist=build_physical_tlist(root,r);
    c->custom_relids=bms_copy(r->relids);
    c->flags=path->flags;
    c->methods=&scan_methods;
    return &c->scan.plan;
}
static const CustomPathMethods methods={.CustomName="GraphExpandPipeline",.PlanCustomPath=plan_pipeline};

static void
consider(PlannerInfo *root,RelOptInfo *r,Index idx,RangeTblEntry *e)
{
    RangeTblFunction *rf;
    FuncExpr *f;
    Path *base;
    CustomPath *p;
    Oid ext;
    char *name;
    if(before_program) before_program(root,r,idx,e);
    if(e->rtekind!=RTE_FUNCTION || e->funcordinality || list_length(e->functions)!=1 ||
       r->reloptkind!=RELOPT_BASEREL || !r->pathlist) return;
    rf=linitial_node(RangeTblFunction,e->functions);
    if(!IsA(rf->funcexpr,FuncExpr)) return;
    f=(FuncExpr*)rf->funcexpr;
    if(!f->funcretset || list_length(f->args)!=6 || f->funcresulttype!=RECORDOID) return;
    name=get_func_name(f->funcid);
    if(!name || strcmp(name,"cypher_native")) return;
    ext=get_extension_oid("pgadj",true);
    if(!OidIsValid(ext) || getExtensionOfObject(ProcedureRelationId,f->funcid)!=ext) return;
    base=linitial(r->pathlist);
    p=makeNode(CustomPath);
    p->path.pathtype=T_CustomScan;
    p->path.parent=r;
    p->path.pathtarget=r->reltarget;
    p->path.param_info=base->param_info;
    p->path.rows=base->rows;
    p->path.disabled_nodes=base->disabled_nodes;
    p->path.startup_cost=base->startup_cost;
    p->path.total_cost=base->total_cost;
    p->flags=CUSTOMPATH_SUPPORT_PROJECTION;
    p->methods=&methods;
    r->pathlist=r->partial_pathlist=NIL;
    add_path(r,&p->path);
}

void
pgadj_program_init(void)
{
    DefineCustomBoolVariable("pgadj.enable_frontier_paths",
                             "Enable cost-guarded reverse and property scans on bound vertex sets.",
                             NULL,&pgadj_frontier_paths,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_trail_batch",
                             "Group disjoint typed path prefixes by vertex before counting.",
                             NULL,&pgadj_trail_batch,true,PGC_USERSET,0,NULL,NULL,NULL);
    RegisterCustomScanMethods(&scan_methods);
    before_program=set_rel_pathlist_hook;
    set_rel_pathlist_hook=consider;
}
