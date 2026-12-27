// P1-0. Keep the openGauss planner ABI separate from both the Lite reader
// shims and the PG18 parser. The extension owns the callbacks for its lifetime.
#include "postgres.h"
#include "fmgr.h"
extern "C" {
PG_FUNCTION_INFO_V1(p1_enable_graph_expand);
}
#include "executor/executor.h"
#include "executor/node/nodeExtensible.h"
#include "miscadmin.h"
#include "optimizer/paths.h"
#include "optimizer/nodegroups.h"
#include "optimizer/pathnode.h"
#include "optimizer/plancat.h"
#include "optimizer/restrictinfo.h"
#include "optimizer/var.h"
#include "access/sysattr.h"
#include "parser/parse_func.h"
#include "utils/lsyscache.h"
#include "utils/guc.h"
#include "commands/explain.h"
#include "graph_reader.h"
#include "catalog/namespace.h"
#include "catalog/pg_proc.h"
#include "utils/syscache.h"
#include "utils/builtins.h"
#include "match_api.h"

// Port of src/access/expand.c. Keep the planner / pull / rescan split, with
// openGauss Extensible* callbacks and the existing snapshot-aware P2 cursor.
namespace {
static_assert(T_FunctionScan == 126 && offsetof(ExtensiblePlan, methods) == 464 &&
              offsetof(ExtensiblePlanState, methods) == 368, "unexpected 7.0.0 SPQ layout");
char name[] = "pgadj.GraphExpand";
struct State {
    ExtensiblePlanState node;
    GraphReader* cursor;
    ExprState* args[5];
    bool started, done;
    int64 scans, nulls, completed[10];
};

void begin(ExtensiblePlanState* node, EState*, int)
{
    if (!superuser()) elog(ERROR, "pgadj: GraphExpand requires a private admin session");
    State* s = (State*)node;
    auto plan = (ExtensiblePlan*)node->ss.ps.plan;
    if (list_length(plan->extensible_exprs) != 5 ||
        node->ss.ss_ScanTupleSlot->tts_tupleDescriptor->natts != 4)
        elog(ERROR, "pgadj: invalid GraphExpand layout");
    const Oid types[] = {INT8OID, INT8OID, INT4OID, INT4OID};
    for (int i = 0; i < 4; ++i)
        if (TupleDescAttr(node->ss.ss_ScanTupleSlot->tts_tupleDescriptor, i)->atttypid != types[i])
            elog(ERROR, "pgadj: invalid GraphExpand column type");
    s->cursor = newGraphReader();
    int i = 0;
    ListCell* lc;
    foreach (lc, plan->extensible_exprs) {
        s->args[i++] = ExecInitExpr((Expr*)lfirst(lc), &node->ss.ps);
    }
}

TupleTableSlot* pull(ScanState* scan)
{
    State* s = (State*)scan;
    auto out = ExecClearTuple(scan->ss_ScanTupleSlot);
    if (s->done) return out;
    if (!s->started) {
        // Like the PG CustomScan, evaluate only when the outer Params exist.
        // All five inputs are pass-by-value. A NULL argument means zero rows.
        Datum args[5];
        for (int i = 0; i < 5; ++i) {
            bool isNull = false;
            args[i] = ExecEvalExprSwitchContext(s->args[i], scan->ps.ps_ExprContext, &isNull);
            if (isNull) {
                ++s->nulls;
                s->done = true;
                return out;
            }
        }
        startGraphReader(s->cursor, args);
        ++s->scans;
        s->started = true;
    }
    int64 row[4];
    if (!nextGraphReader(s->cursor, row)) {
        s->done = true;
        return out;
    }
    out->tts_values[0] = Int64GetDatum(row[0]);
    out->tts_values[1] = Int64GetDatum(row[1]);
    out->tts_values[2] = Int32GetDatum((int32)row[2]);
    out->tts_values[3] = Int32GetDatum((int32)row[3]);
    for (int i = 0; i < 4; ++i) out->tts_isnull[i] = false;
    return ExecStoreVirtualTuple(out);
}

bool recheck(ScanState*, TupleTableSlot*) { return true; }

TupleTableSlot* run(ExtensiblePlanState* node)
{
    if (node->ss.ps.state->es_epqTupleSet)
        elog(ERROR, "pgadj: GraphExpand does not support row-lock rechecks");
    return ExecScan(&node->ss, pull, recheck);
}

void finish(ExtensiblePlanState* node)
{
    ExecClearTuple(node->ss.ss_ScanTupleSlot);
}

void rescan(ExtensiblePlanState* node)
{
    State* s = (State*)node;
    finish(node);
    if (s->started) addGraphStats(s->cursor, s->completed);
    s->started = s->done = false;
    // No base RTI for EvalPlanQual. Do not index es_epqScanDone[-1].
    if (node->ss.ps.state->es_epqScanDone)
        elog(ERROR, "pgadj: GraphExpand does not support row-lock rechecks");
    ExecScanReScan(&node->ss);
}

void explain(ExtensiblePlanState* node, List*, ExplainState* es)
{
    State* s = (State*)node;
    ExplainPropertyText("Traversal", "One hop, streaming", es);
    if (!es->analyze) return;

    // Include a partially consumed final scan, e.g. LIMIT stopped the parent.
    // Do not advance the cursor or mutate the counters during EXPLAIN.
    int64 totals[10];
    memcpy(totals, s->completed, sizeof(totals));
    if (s->started) addGraphStats(s->cursor, totals);
    ExplainPropertyLong("Seed scans", s->scans, es);
    ExplainPropertyLong("Null inputs", s->nulls, es);
    const char* labels[] = {
        "Arcs before SQL filter", "Arcs examined", "XD frames", "Dense directory blocks",
        "Dense groups", "Dense shard heads", "Dense internal blocks", "Dense leaves",
        "Max tree height", "Pruned children"
    };
    for (int i = 0; i < 10; ++i) ExplainPropertyLong(labels[i], totals[i], es);
}

ExtensibleExecMethods exec = {name, begin, run, finish, rescan, explain};

Node* createState(ExtensiblePlan*)
{
    auto s = (State*)palloc0(sizeof(State));
    NodeSetTag(&s->node, T_ExtensiblePlanState);
    s->node.methods = &exec;
    return (Node*)s;
}
ExtensiblePlanMethods plans = {name, createState};

#include "match_plan.inc"

Plan* planExpand(PlannerInfo* root, RelOptInfo* rel, ExtensiblePath* path,
                 List* tl, List* clauses, List*)
{
    auto c = makeNode(ExtensiblePlan);
    auto f = (FuncExpr*)root->simple_rte_array[rel->relid]->funcexpr;
    c->scan.plan.targetlist = tl;
    // Aggregate and join planning need the same placement as a FunctionScan.
    c->scan.plan.exec_type = EXEC_ON_DATANODES;
    c->scan.plan.exec_nodes = ng_convert_to_exec_nodes(
        &path->path.distribution, path->path.locator_type, RELATION_ACCESS_READ);
    c->scan.plan.qual = extract_actual_clauses(clauses, false);
    // scanrelid zero: the underlying RTE is a function, not a table to open.
    c->extensible_plan_tlist = build_physical_tlist(root, rel);
    ListCell *col, *attr;
    forboth(col, c->extensible_plan_tlist, attr, root->simple_rte_array[rel->relid]->eref->colnames)
        ((TargetEntry*)lfirst(col))->resname = pstrdup(strVal(lfirst(attr)));
    c->extensible_exprs = (List*)copyObject(f->args);
    c->flags = path->flags;
    c->methods = list_length(f->args)==3 ? &matchPlans : &plans;
    return &c->scan.plan;
}
ExtensiblePathMethods paths = {name, planExpand};
THR_LOCAL set_rel_pathlist_hook_type prior = nullptr;
THR_LOCAL bool installed = false;

void consider(PlannerInfo* root, RelOptInfo* rel, Index idx, RangeTblEntry* e)
{
    if (prior) prior(root, rel, idx, e);
    if (e->rtekind != RTE_FUNCTION || e->funcordinality || !e->funcexpr || !IsA(e->funcexpr, FuncExpr) ||
        rel->reloptkind != RELOPT_BASEREL || list_length(rel->pathlist) != 1 ||
        root->parse->commandType != CMD_SELECT || root->parse->rowMarks) return;
    auto f = (FuncExpr*)e->funcexpr;
    if (!f->funcretset || f->funcresulttype != RECORDOID || !superuser()) return;
    auto label = get_func_name(f->funcid);
    if (!label) return;
    bool match = !strcmp(label, "cypher") && physicalCypher(f);
    if (match) {
        MatchProgram *p = compileMatch(f->args);
        if (!p || rel->max_attr != p->visible) return;
    } else {
        if (strcmp(label, "graph_expand") || list_length(f->args)!=5 || rel->max_attr!=4) return;
        const Oid types[] = {INT8OID, INT4OID, INT4OID, INT8OID, INT8OID};
        List* qualified = list_make2(makeString(pstrdup("pgadj_p0")), makeString(label));
        if (f->funcid != LookupFuncName(qualified, 5, types, true)) return;
    }
    auto base = (Path*)linitial(rel->pathlist);
    if (base->pathtype != T_FunctionScan) return;
    ListCell* lc;
    // INDEX_VAR identifies individual output columns only. Whole-row Vars
    // in projections or restrictions must keep the SQL function path.
    if (rel->min_attr != 0 || rel->attr_needed[0]) return;
    Bitmapset* used = nullptr;
    foreach (lc, rel->baserestrictinfo)
        pull_varattnos((Node*)((RestrictInfo*)lfirst(lc))->clause, idx, &used);
    if (bms_is_member(-FirstLowInvalidHeapAttributeNumber, used)) return;
    // Do not change evaluation semantics of volatile or set-valued inputs.
    // Keep Vars in extensible_exprs for create_extensible_plan to parameterize.
    foreach (lc, f->args) {
        Node* a = (Node*)lfirst(lc);
        if (!IsA(a, Const) && !IsA(a, Param) && !IsA(a, Var)) return;
    }
    auto p = makeNode(ExtensiblePath);
    p->path = *base;  // Preserve the original distribution, cost and row estimates.
    NodeSetTag(&p->path, T_ExtensiblePath);
    p->path.pathtype = T_ExtensiblePlan;
    p->flags = EXTENSIBLEPATH_SUPPORT_PROJECTION;
    p->methods = &paths;
    rel->pathlist = list_make1(p);
    // Unlike PostgreSQL, set_function_pathlist already ran set_cheapest.
    set_cheapest(rel, root);
}

// The methods hash belongs to the process, whereas planner hooks are TLS.
// Serialize only first registration, including concurrent first connections.
pthread_mutex_t registration = PTHREAD_MUTEX_INITIALIZER;
void registerPlan()
{
    pthread_mutex_lock(&registration);
    PG_TRY();
    {
        // Standalone backends skip PostmasterMain's initialization.
        if (!IsUnderPostmaster) InitExtensiblePlanMethodsHashTable();
        if (!GetExtensiblePlanMethods(matchName,true)) RegisterExtensiblePlanMethods(&matchPlans);
        if (GetExtensiblePlanMethods(matchName,false)!=&matchPlans)
            elog(ERROR,"pgadj: conflicting GraphMatch provider");
        auto existing = GetExtensiblePlanMethods(name, true);
        if (!existing) RegisterExtensiblePlanMethods(&plans);
        if (GetExtensiblePlanMethods(name, false) != &plans)
            elog(ERROR, "pgadj: conflicting GraphExpand provider");
    }
    PG_CATCH();
    {
        pthread_mutex_unlock(&registration);
        PG_RE_THROW();
    }
    PG_END_TRY();
    pthread_mutex_unlock(&registration);
}
}

extern "C" Datum p1_enable_graph_expand(PG_FUNCTION_ARGS)
{
    // Keep the hook local to one dedicated session. A pool can move a
    // session to another worker, and a global plan could outlive the opt-in.
    if (!superuser() || strcmp(GetConfigOption("enable_thread_pool", false, false), "off") ||
        strcmp(GetConfigOption("enable_global_plancache", false, false), "off"))
        elog(ERROR, "pgadj: use a dedicated admin backend without global plan cache");
    registerPlan();
    if (!installed) {
        prior = set_rel_pathlist_hook;
        set_rel_pathlist_hook = consider;
        installed = true;
    }
    PG_RETURN_BOOL(true);
}
