// One physical node per contiguous read-only MATCH. Only ordinary
// expressions are serialized by the host. Compile once per executor state.
char matchName[]="pgadj.GraphMatch";
struct MatchState {
    ExtensiblePlanState node;
    MemoryContext context;
    MatchProgram *pattern;
    ExprState *graph,*params;
    OverrideSearchPath path;
    void *cursor;
    MatchMetrics completed,now;
    int64 scans;
    bool done;
};

MatchProgram *compileMatch(List *args)
{
    if (list_length(args)!=3 || !IsA(linitial(args),Const) || !IsA(lsecond(args),Const)) return nullptr;
    Const *query=(Const*)lsecond(args);
    if (query->constisnull || query->consttype!=TEXTOID) return nullptr;
    return og_match(TextDatumGetCString(PG_DETOAST_DATUM(query->constvalue)));
}

bool physicalCypher(FuncExpr *f)
{
    if (list_length(f->args)!=3) return false;
    const Oid types[]={TEXTOID,TEXTOID,JSONBOID};
    List *qualified=list_make2(makeString(pstrdup("pgadj")),makeString(pstrdup("cypher")));
    if (f->funcid!=LookupFuncName(qualified,3,types,true)) return false;
    HeapTuple t=SearchSysCache1(PROCOID,ObjectIdGetDatum(f->funcid));
    if (!HeapTupleIsValid(t)) return false;
    bool null;
    Datum fn=SysCacheGetAttr(PROCOID,t,Anum_pg_proc_prosrc,&null);
    bool ok=!null && !strcmp(TextDatumGetCString(fn),"p4_cypher");
    Datum lib=SysCacheGetAttr(PROCOID,t,Anum_pg_proc_probin,&null);
    ok=ok && !null && !strcmp(TextDatumGetCString(lib),"$libdir/pgadj_p0");
    ReleaseSysCache(t);
    return ok;
}

void beginMatch(ExtensiblePlanState *node,EState *estate,int)
{
    if (!superuser()) elog(ERROR,"pgadj: GraphMatch requires a private admin session");
    MatchState *s=(MatchState*)node;
    auto plan=(ExtensiblePlan*)node->ss.ps.plan;
    s->pattern=compileMatch(plan->extensible_exprs);
    if (!s->pattern || s->pattern->visible!=node->ss.ss_ScanTupleSlot->tts_tupleDescriptor->natts)
        elog(ERROR,"pgadj: invalid GraphMatch layout");
    s->graph=ExecInitExpr((Expr*)linitial(plan->extensible_exprs),&node->ss.ps);
    s->params=ExecInitExpr((Expr*)lthird(plan->extensible_exprs),&node->ss.ps);
    s->context=AllocSetContextCreate(estate->es_query_cxt,"pgadj graph scan",ALLOCSET_DEFAULT_SIZES);
    s->path.schemas=list_make1_oid(get_namespace_oid("pgadj_p0",false));
    s->path.addCatalog=true;
}

TupleTableSlot *pullMatch(ScanState *scan)
{
    MatchState *s=(MatchState*)scan;
    auto out=ExecClearTuple(scan->ss_ScanTupleSlot);
    if (s->done) return out;
    // Avoid search-path manipulation when a binding is already buffered.
    if (!graphMatchNeedsSPI(s->cursor)) {
        s->done=!pullGraphMatch(s->cursor,out->tts_values,out->tts_isnull,&s->now);
        return s->done ? out : ExecStoreVirtualTuple(out);
    }
    Datum graph=0,params=0;
    if (!s->cursor) {
        bool a=false,b=false;
        graph=ExecEvalExprSwitchContext(s->graph,scan->ps.ps_ExprContext,&a);
        params=ExecEvalExprSwitchContext(s->params,scan->ps.ps_ExprContext,&b);
        if (a || b) { s->done=true; return out; }
        ++s->scans;
    }
    MemoryContext old=MemoryContextSwitchTo(s->context);
    // Preserve the function's fixed catalog search path for internal SQL.
    PushOverrideSearchPath(&s->path);
    PG_TRY();
    {
        if (!s->cursor) s->cursor=startGraphMatch(s->pattern,out->tts_tupleDescriptor,graph,params);
        s->done=!pullGraphMatch(s->cursor,out->tts_values,out->tts_isnull,&s->now);
    }
    PG_CATCH();
    {
        MemoryContextSwitchTo(old);
        PopOverrideSearchPath();
        PG_RE_THROW();
    }
    PG_END_TRY();
    PopOverrideSearchPath();
    MemoryContextSwitchTo(old);
    return s->done ? out : ExecStoreVirtualTuple(out);
}

TupleTableSlot *runMatch(ExtensiblePlanState *node)
{
    if (node->ss.ps.state->es_epqTupleSet)
        elog(ERROR,"pgadj: GraphMatch does not support row-lock rechecks");
    return ExecScan(&node->ss,pullMatch,recheck);
}
void endMatch(ExtensiblePlanState *node)
{
    finish(node);
    MatchState *s=(MatchState*)node;
    if (s->context) MemoryContextDelete(s->context);
    s->context=nullptr;
}
void againMatch(ExtensiblePlanState *node)
{
    MatchState *s=(MatchState*)node;
    if (node->ss.ps.state->es_epqScanDone)
        elog(ERROR,"pgadj: GraphMatch does not support row-lock rechecks");
    finish(node);
    MemoryContextResetAndDeleteChildren(s->context);
    s->cursor=nullptr;
    s->done=false;
    s->completed.add(s->now);
    s->now=MatchMetrics{};
    ExecScanReScan(&node->ss);
}

void describeMatch(ExtensiblePlanState *node,List*,ExplainState *es)
{
    MatchState *s=(MatchState*)node;
    const MatchProgram &p=*s->pattern;
    const GraphPlan &g=*p.slots[p.anchor].fields;
    bool eq=false;
    for (int i=0;i<g.ntests;i++) eq|=g.tests[i].compare==2;
    ExplainPropertyText("Anchor",eq ? "NodeSeek (host index eligible)" : "NodeScan",es);
    ExplainPropertyText("Graph access","X1 / XD / Dense adjacency",es);
    for (int i=0;i<p.nsteps;i++) {
        const MatchStep &step=p.steps[i];
        char label[32],detail[160];
        snprintf(label,sizeof(label),"Step %d",i+1);
        snprintf(detail,sizeof(detail),"%s %s %d to %d %s [%d..%s]",
                 step.search==GM_FIXED ? "Fixed" : step.search==GM_DFS ? "DFS" : "BFS pruning",
                 step.into ? "Expand(Into)" : "Expand(All)",step.from,step.to,
                 step.direction>0 ? "out" : step.direction<0 ? "in" : "both",step.lo,
                 step.hi==INT_MAX ? "*" : psprintf("%d",step.hi));
        ExplainPropertyText(label,detail,es);
    }
    if (p.aggregate) ExplainPropertyText("Aggregate","Count",es);
    if (p.distinct) ExplainPropertyText("Distinct","Projected values",es);
    if (p.nsort) ExplainPropertyLong("Sort keys",p.nsort,es);
    if (p.limit.set) ExplainPropertyText("Limit",p.nsort || p.distinct || p.aggregate ? "Upper" : "Streaming",es);
    if (!es->analyze) return;
    MatchMetrics total=s->completed;
    total.add(s->now);
    ExplainPropertyLong("UBTree starts",total.seeks,es);
    ExplainPropertyLong("Ustore scans",total.scans,es);
    for (int i=0;i<p.nsteps;i++) {
        auto m=total.steps[i];
        if (p.steps[i].search==GM_BFS) {
            m.opens=total.expansions;
            m.examined=total.arcs;
            m.yields=total.matches;
        }
        char label[48],detail[192];
        snprintf(label,sizeof(label),"Step %d activity",i+1);
        snprintf(detail,sizeof(detail),"opens=%ld arcs=%ld edge_rejects=%ld bindings=%ld",
                 (long)m.opens,(long)m.examined,(long)m.repeated,(long)m.yields);
        ExplainPropertyText(label,detail,es);
    }
    ExplainPropertyLong("Scans",s->scans,es);
    ExplainPropertyLong("Start nodes",total.starts,es);
    ExplainPropertyLong("Expansions",total.expansions,es);
    ExplainPropertyLong("Arcs examined",total.arcs,es);
    ExplainPropertyLong("Max depth",total.maxDepth,es);
    ExplainPropertyLong("Repeated edges rejected",total.rejected,es);
    ExplainPropertyLong("BFS arcs",total.visits,es);
    ExplainPropertyLong("BFS duplicates",total.duplicate,es);
    ExplainPropertyLong("Topology matches",total.matches,es);
    ExplainPropertyLong("Property batches",total.batches,es);
    ExplainPropertyLong("Vertex rows fetched",total.vertices,es);
    ExplainPropertyLong("Edge rows fetched",total.edges,es);
    ExplainPropertyLong("Reference hits",total.hits,es);
    ExplainPropertyLong("Limit stops",total.stopped,es);
    ExplainPropertyLong("Rows emitted",total.emitted,es);
}
ExtensibleExecMethods matchExec={matchName,beginMatch,runMatch,endMatch,againMatch,describeMatch};
Node *createMatch(ExtensiblePlan*)
{
    auto s=(MatchState*)palloc0(sizeof(MatchState));
    NodeSetTag(&s->node,T_ExtensiblePlanState);
    s->node.methods=&matchExec;
    return (Node*)s;
}
ExtensiblePlanMethods matchPlans={matchName,createMatch};
