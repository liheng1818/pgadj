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
#include "optimizer/cost.h"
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
bool pgadj_correlate=true,pgadj_predicate_cache=true;
bool pgadj_endpoint_guard=true;
bool pgadj_late_topk=true,pgadj_reverse_membership=true;
bool pgadj_sorted_routes=true,pgadj_distance_fusion=true,pgadj_traversal_filters=true;
bool pgadj_reach_sets=true;
bool pgadj_endpoint_batches=true,pgadj_distinct_fusion=true;
bool pgadj_verify_estimates=false;
bool pgadj_pattern_search=true,pgadj_plan_cache=true;
bool pgadj_bidirectional=true,pgadj_factor=true,pgadj_batch_tid=true;
bool pgadj_frontier_paths=true,pgadj_trail_batch=true,pgadj_graph_costs=true;
static set_rel_pathlist_hook_type before_program;
typedef struct {
    CustomScanState css;
    ExprState *args[6];
    MemoryContext ctx;
    GInfo info;
    GQuery *q;
    bool done,writing,unified;
    int nargs;
} ProgramState;

static void
begin(CustomScanState *node,EState *estate,int flags)
{
    ProgramState *s=(ProgramState *)node;
    CustomScan *plan=(CustomScan *)node->ss.ps.plan;
    s->ctx=AllocSetContextCreate(estate->es_query_cxt,"pgadj Cypher pipeline",ALLOCSET_DEFAULT_SIZES);
    s->nargs=list_length(plan->custom_exprs);
    s->unified=intVal(lthird(plan->custom_private))!=0;
    s->writing=s->nargs==3 && !s->unified;
    for(int j=0;j<s->nargs;j++)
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
        for(int i=0;i<s->nargs;i++){
            bool z;
            a[i]=ExecEvalExpr(s->args[i],scan->ps.ps_ExprContext,&z);
            if(z) ereport(ERROR,(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),errmsg("pgadj: null pipeline input")));
        }
        s->info.linear=!intVal(linitial(((CustomScan *)scan->ps.plan)->custom_private));
        if(s->writing && !s->unified){
            gx_write(a,out,&s->info);
            s->done=true;
            MemoryContextSwitchTo(old);
            return ExecStoreVirtualTuple(out);
        }
        s->q=gx_execute(a,out->tts_tupleDescriptor,&s->info,s->unified,&s->writing);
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
    s->info.ops=s->info.choices=NULL;
    s->done=false;
    MemoryContextReset(s->ctx);
}
static void rescan(CustomScanState *node){
    ProgramState *s=(ProgramState *)node;
    if(s->writing && (s->done || s->q))
        ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),errmsg("pgadj: cannot rescan a write pipeline")));
    finish(node);ExecScanReScan(&node->ss);
}
static void explain(CustomScanState *node,List *ancestors,ExplainState *es){
    ProgramState *state=(ProgramState *)node;
    GInfo copy=state->info;
    GInfo *s=&copy;
    List *meta=((CustomScan *)node->ss.ps.plan)->custom_private;
    ExplainPropertyText("Graph path",intVal(linitial(meta))?"Adaptive":"Forward",es);
    ExplainPropertyText("Graph planner",strVal(lsecond(meta)),es);
    ExplainPropertyText("Execution","C / typed slots / GraphExpand",es);
    if(es->analyze){
        if(!state->writing) gx_explain_stats(state->q,&s->storage);
        ExplainPropertyText("Operators",s->ops?s->ops:"",es);
        ExplainPropertyText("Graph decisions",s->choices?s->choices:"",es);
#define STAT(k,v) ExplainPropertyUInteger(k,NULL,s->v,es)
        if(((ProgramState *)node)->writing){
            STAT("Vector assignments",vector_rows);
            STAT("Write prelock us",prelock_us);
            STAT("Write match us",prefix_us);
            STAT("Detach collect us",detach_us);
            STAT("Heap and indexes us",heap_us);
            STAT("Graph maintenance us",publish_us);
            STAT("Heap and indexes WAL bytes",heap_wal);
            STAT("Graph maintenance WAL bytes",publish_wal);
            STAT("Maintenance arcs examined",changed_arcs);
            STAT("Dense local edits",dense_edits);
            STAT("Sparse local edits",sparse_edits);
            STAT("Delete vertex inputs",delete_inputs);
            STAT("Unique detach expands",detach_visits);
            STAT("Unique edge deletes",delete_edge_keys);
            STAT("Locked write targets",write_locks);
            STAT("Heap write batches",write_batches);
        }
        STAT("MATCH scopes",ir_matches);
        STAT("Pattern edges",ir_edges);
        STAT("Frontier alternatives",alternatives);
        STAT("Cost rejections",denied);
        STAT("Verified sources",verified);
        STAT("Verified forward edges",exact_edges);
        STAT("Minimum sample degree",sample_min);
        STAT("Maximum sample degree",sample_max);
        STAT("Capped samples",sample_capped);
        STAT("Batch reuse hits",cache_hits);
        STAT("Batch fills",cache_misses);
        STAT("Existence set builds",semi_builds);
        STAT("Existence probes",semi_hits);
        STAT("TopK replacements",heap_updates);
        STAT("Seed heap rows",seed_rows);
        STAT("Seed text rejects",seed_rejects);
        STAT("Vertex index seeks",index_seeds);
        STAT("Vertex heap scans",heap_scans);
        STAT("NODE routes",storage.routes);
        STAT("XD routes",storage.xd);
        STAT("Dense routes",storage.dense);
        STAT("Dense leaves",storage.leaves);
        STAT("Edges examined",storage.arcs);
        STAT("Adjacency batches",storage.batches);
        STAT("Packed keys",storage.packed);
        STAT("Ordered frontiers",storage.ordered);
        STAT("Bitmap ordered frontiers",bitmap_sorts);
        STAT("Vertex inline",storage.vertex_inline);
        STAT("Vertex heap",storage.vertex_heap);
        STAT("Edge inline",storage.edge_inline);
        STAT("Edge heap",storage.edge_heap);
        STAT("Groups",groups);
        STAT("Shortest paths",paths);
        STAT("BFS vertices",visited);
        STAT("BFS starts",searches);
        STAT("Bidirectional searches",pairs);
        STAT("Edge filter rejects",edge_rejects);
        STAT("Vertex binding hits",binding_hits);
        STAT("TopK properties deferred",deferred);
        STAT("TopK properties resolved",late_reads);
        STAT("Endpoint guard rejects",guard_rejects);
        STAT("Reverse guard edges",guard_edges);
        STAT("Distance answers",distance_only);
        STAT("Distance targets reached",wave_hits);
        STAT("Distance layer cutoffs",wave_stops);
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
        STAT("Pruned columns",pruned_cols);
        STAT("Unused edge payloads",skipped_payloads);
        STAT("Target seeks",seeks);
        STAT("Streaming cursors",streams);
        STAT("Limit stops",stops);
        STAT("TID windows",tid_windows);
        STAT("TID keys",tid_keys);
        STAT("TID window bytes",tid_bytes);
        STAT("Vertex heap block runs",heap_runs);
        STAT("Shared expressions",common);
        STAT("Factorized inputs",factored);
        STAT("Logical products",products);
        STAT("Rows materialized",materialized);
        STAT("Distinct rows streamed",forwarded);
        STAT("Endpoints counted directly",counted);
        STAT("Peak visited set bytes",visited_bytes);
        STAT("Stage bytes sampled",peak);
        STAT("Syntax hits",syntax_hits);
        STAT("Mapping decode hits",model_hits);
        STAT("Pattern plan hits",plan_hits);
        STAT("Stale orders",invalidations);
        STAT("Orders costed",candidates);
        STAT("Patterns reordered",reorders);
        STAT("Pattern budget skips",budget_skips);
        STAT("Correlated source hits",correlation_hits);
        STAT("Correlated source builds",correlation_builds);
        STAT("Correlated fallbacks",correlation_fallbacks);
        STAT("Predicate reuse",predicate_hits);
        STAT("Predicate evaluations",predicate_misses);
        STAT("Route keys",route_keys);
        STAT("Route blocks",route_blocks);
        STAT("Reachability hits",reach_reuse);
        STAT("Reachability states",reach_visits);
        STAT("Cyclic suffixes",reach_cycles);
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
    c->custom_private=copyObject(path->custom_private);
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
    if(!f->funcretset || f->funcresulttype!=RECORDOID) return;
    name=get_func_name(f->funcid);
    if(!name || !((!strcmp(name,"cypher_native") && list_length(f->args)==6) ||
                  ((!strcmp(name,"cypher_write") || !strcmp(name,"cypher")) && list_length(f->args)==3))) return;
    ext=get_extension_oid("pgadj",true);
    if(!OidIsValid(ext) || getExtensionOfObject(ProcedureRelationId,f->funcid)!=ext) return;
    base=linitial(r->pathlist);
    {
        Node *cy=list_nth(f->args,1);
        GEstimate est={.rows=base->rows,.work=base->rows,.adaptive=true};
        Cost forward,adaptive;
        char *detail;
        if(list_length(f->args)==3 && base->param_info)
            ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                           errmsg("pgadj: use cypher_native for correlated reads")));
        if(!strcmp(name,"cypher_write")){
            est=(GEstimate){.rows=1,.work=100,.known=true};
        }else if(superuser() && IsA(cy,Const) && !((Const *)cy)->constisnull &&
           ((Const *)cy)->consttype==TEXTOID)
            est=gx_estimate(((Const *)cy)->constvalue);
        r->rows=clamp_row_est(est.rows);
        /* Stages finish before the first pull. The second path pays for
         * sampling and can switch to a cheaper access at a WITH barrier.
         * Discount is a prior, not a substituted execution measurement. */
        forward=cpu_operator_cost*est.work;
        adaptive=cpu_operator_cost*(8+0.80*est.work);
        detail=psprintf("%s work=%.1f forward=%.4f %s",
                       est.known?"AST":"runtime text",est.work,forward,
                       est.adaptive?psprintf("adaptive=%.4f",adaptive):"no frontier");
        r->pathlist=r->partial_pathlist=NIL;
        for(int mode=0;mode<=(est.adaptive?1:0);mode++){
            p=makeNode(CustomPath);
            p->path.pathtype=T_CustomScan;
            p->path.parent=r;
            p->path.pathtarget=r->reltarget;
            p->path.param_info=base->param_info;
            p->path.rows=r->rows;
            p->path.disabled_nodes=base->disabled_nodes;
            p->path.startup_cost=base->startup_cost+(mode?adaptive:forward);
            p->path.total_cost=p->path.startup_cost+cpu_tuple_cost*r->rows;
            p->flags=CUSTOMPATH_SUPPORT_PROJECTION;
            p->methods=&methods;
            p->custom_private=list_make3(makeInteger(mode),makeString(detail),makeInteger(!strcmp(name,"cypher")));
            add_path(r,&p->path);
        }
    }
}

void
pgadj_program_init(void)
{
    DefineCustomBoolVariable("pgadj.verify_frontier_estimates",
                             "Count the full first hop separately for diagnostic plans only.",
                             NULL,&pgadj_verify_estimates,false,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_graph_costs",
                             "Rank legal frontier alternatives by cost before guarded execution.",
                             NULL,&pgadj_graph_costs,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_frontier_paths",
                             "Enable cost-guarded reverse and property scans on bound vertex sets.",
                             NULL,&pgadj_frontier_paths,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_pattern_search","Cost connected patterns with at most eight arms.",
                             NULL,&pgadj_pattern_search,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_plan_cache","Cache immutable syntax and guarded arm orders.",
                             NULL,&pgadj_plan_cache,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_correlate","Group keyed correlated trails by source and endpoint.",
                             NULL,&pgadj_correlate,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_predicate_cache","Reuse invariant node predicate results within a stage.",
                             NULL,&pgadj_predicate_cache,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_traversal_filters","Apply local edge comparisons and memoize constant vertex restrictions.",
                             NULL,&pgadj_traversal_filters,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_reverse_membership","Traverse backwards from selective membership predicates.",
                             NULL,&pgadj_reverse_membership,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_late_topk","Resolve non-ordering vertex projections only for retained Top-K rows.",
                             NULL,&pgadj_late_topk,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_endpoint_guard","Prune fixed expansions using the predecessors of bound endpoint keys.",
                             NULL,&pgadj_endpoint_guard,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_distance_fusion","Scan one breadth wave for a bound set of distance targets.",
                             NULL,&pgadj_distance_fusion,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_sorted_routes","Decode sorted vertex batches under a shared NODE page lock.",
                             NULL,&pgadj_sorted_routes,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_distinct_fusion","Stream DISTINCT into a compatible aggregate.",
                             NULL,&pgadj_distinct_fusion,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_endpoint_batches","Read native BFS adjacency in validated batches.",
                             NULL,&pgadj_endpoint_batches,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_reach_sets","Use reachability for membership-only collections and distinct endpoints.",
                             NULL,&pgadj_reach_sets,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_batch_tid","Order property reads by vertex heap TID.",
                             NULL,&pgadj_batch_tid,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_factor","Count independent branches by multiplicity.",
                             NULL,&pgadj_factor,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_bidirectional","Expand the smaller breadth layer of a bound pair.",
                             NULL,&pgadj_bidirectional,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.enable_trail_batch",
                             "Reuse repeated vertex expansions and group disjoint typed prefixes.",
                             NULL,&pgadj_trail_batch,true,PGC_USERSET,0,NULL,NULL,NULL);
    RegisterCustomScanMethods(&scan_methods);
    before_program=set_rel_pathlist_hook;
    set_rel_pathlist_hook=consider;
}
