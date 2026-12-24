/* PG18 planning bridge for the distinct reachable-set operator.
 * Keep the actual FunctionScan as an executable fallback. */
#include "postgres.h"
#include "fmgr.h"
#include "reach.h"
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

static set_rel_pathlist_hook_type prior;
static bool enabled;
int pgadj_reach_force;
bool pgadj_reach_adaptive;
typedef struct {
    CustomScanState css;
    ExprState *args[8];
    MemoryContext ctx;
    Reach *cursor;
    ReachMetrics metrics;
    int mode,pos,len;
    bool done;
    uint64 ids[512];
} State;

static void
begin(CustomScanState *node,EState *estate,int flags)
{
    State *s=(State *)node;
    CustomScan *plan=(CustomScan *)node->ss.ps.plan;
    s->ctx=AllocSetContextCreate(estate->es_query_cxt,"pgadj reach state",ALLOCSET_DEFAULT_SIZES);
    s->mode=intVal(linitial(plan->custom_private));
    for(int i=0;i<8;i++)
        s->args[i]=ExecInitExpr(list_nth(plan->custom_exprs,i),&node->ss.ps);
}

static TupleTableSlot *
pull(ScanState *scan)
{
    State *s=(State *)scan;
    TupleTableSlot *out=ExecClearTuple(scan->ss_ScanTupleSlot);
    if(s->pos==s->len){
        MemoryContext old;
        if(s->done) return out;
        old=MemoryContextSwitchTo(s->ctx);
        if(!s->cursor){
            Datum a[8];
            bool null=false;
            for(int i=0;i<8;i++){
                bool z;
                a[i]=ExecEvalExpr(s->args[i],scan->ps.ps_ExprContext,&z);
                null|=z;
            }
            if(null){s->done=true;MemoryContextSwitchTo(old);return out;}
            s->cursor=pgadj_reach_open(a,s->mode,&s->metrics);
        }
        s->pos=s->len=0;
        do {
            if(!pgadj_reach_next(s->cursor,&s->ids[s->len])){s->done=true;break;}
            s->len++;
        } while(s->len<(s->metrics.effective==1 ? 1 : s->metrics.effective==2 ? 128 : 512));
        MemoryContextSwitchTo(old);
        if(!s->len) return out;
        s->metrics.batches++;
    }
    out->tts_values[0]=Int64GetDatum(s->ids[s->pos++]);
    out->tts_isnull[0]=false;
    return ExecStoreVirtualTuple(out);
}
static bool check(ScanState *scan,TupleTableSlot *slot){return true;}
static TupleTableSlot *run(CustomScanState *node){return ExecScan(&node->ss,pull,check);}
static void finish(CustomScanState *node){
    State *s=(State *)node;
    if(s->cursor){pgadj_reach_close(s->cursor);s->cursor=NULL;}
    s->done=false;
    s->pos=s->len=0;
    MemoryContextReset(s->ctx);
}
static void rescan(CustomScanState *node){finish(node);ExecScanReScan(&node->ss);}
static void explain(CustomScanState *n,List *ancestors,ExplainState *es){
    State *s=(State *)n;
    List *m=((CustomScan *)n->ss.ps.plan)->custom_private;
    ExplainPropertyText("Traversal","BFS DISTINCT excluding seeds",es);
    ExplainPropertyInteger("Planned path",NULL,s->mode,es);
    ExplainPropertyInteger("Estimated degree",NULL,intVal(lsecond(m)),es);
    ExplainPropertyFloat("Estimated volume",NULL,floatVal(lthird(m)),1,es);
    ExplainPropertyFloat("Function cost",NULL,floatVal(lfourth(m)),3,es);
    if(es->analyze){
        ExplainPropertyInteger("Effective path",NULL,s->metrics.effective,es);
        ExplainPropertyUInteger("Scans",NULL,s->metrics.opens,es);
        ExplainPropertyUInteger("Edges examined",NULL,s->metrics.edges,es);
        ExplainPropertyUInteger("Rows pulled",NULL,s->metrics.rows,es);
        ExplainPropertyUInteger("Batches",NULL,s->metrics.batches,es);
        ExplainPropertyUInteger("Ordered frontiers",NULL,s->metrics.ordered,es);
    }
}
static const CustomExecMethods exec_methods={
    .CustomName="PgAdjDistinct",.BeginCustomScan=begin,.ExecCustomScan=run,
    .EndCustomScan=finish,.ReScanCustomScan=rescan,.ExplainCustomScan=explain
};
static Node *make_state(CustomScan *p){
    State *s=palloc0(sizeof(State));
    NodeSetTag(&s->css,T_CustomScanState);
    s->css.methods=&exec_methods;
    return (Node *)s;
}
static const CustomScanMethods scan_methods={"PgAdjDistinct",make_state};
static Plan *
plan_reach(PlannerInfo *root,RelOptInfo *r,CustomPath *path,List *tl,List *clauses,List *children)
{
    CustomScan *c=makeNode(CustomScan);
    RangeTblFunction *rf=linitial_node(RangeTblFunction,root->simple_rte_array[r->relid]->functions);
    FuncExpr *fn=castNode(FuncExpr,rf->funcexpr);
    c->scan.plan.targetlist=tl;
    c->scan.plan.qual=extract_actual_clauses(clauses,false);
    c->custom_exprs=copyObject(fn->args);
    c->custom_private=path->custom_private;
    c->custom_scan_tlist=build_physical_tlist(root,r);
    c->custom_relids=bms_copy(r->relids);
    c->flags=path->flags;
    c->methods=&scan_methods;
    return &c->scan.plan;
}
static const CustomPathMethods paths={.CustomName="PgAdjDistinct",.PlanCustomPath=plan_reach};
static int hint(FuncExpr *fn,int pos,int fallback){
    Node *n=list_nth(fn->args,pos);
    if(IsA(n,Const) && !((Const*)n)->constisnull && ((Const*)n)->consttype==INT4OID){
        int a=DatumGetInt32(((Const*)n)->constvalue);
        if(a>0) return a;
    }
    return fallback;
}
static void
consider(PlannerInfo *root,RelOptInfo *r,Index idx,RangeTblEntry *e)
{
    RangeTblFunction *rf;
    FuncExpr *f;
    Path *base;
    ParamPathInfo *paraminfo;
    int disabled;
    Oid ext;
    int hops,n,degree,second;
    double layer,rows=0,vol=0,funcost;
    char *name;
    if(prior) prior(root,r,idx,e);
    if(!enabled || !superuser() || e->rtekind!=RTE_FUNCTION || e->funcordinality ||
       list_length(e->functions)!=1 || r->reloptkind!=RELOPT_BASEREL || list_length(r->pathlist)!=1) return;
    rf=linitial_node(RangeTblFunction,e->functions);
    if(!IsA(rf->funcexpr,FuncExpr)) return;
    f=(FuncExpr*)rf->funcexpr;
    if(!f->funcretset || list_length(f->args)!=8 || f->funcresulttype!=INT8OID) return;
    name=get_func_name(f->funcid);
    if(!name || strcmp(name,"reach")) return;
    ext=get_extension_oid("pgadj",true);
    if(!OidIsValid(ext) || getExtensionOfObject(ProcedureRelationId,f->funcid)!=ext ||
       contain_volatile_functions((Node*)f->args) || !func_strict(f->funcid)) return;
    base=linitial(r->pathlist);
    if(base->pathtype!=T_FunctionScan || base->pathkeys) return;
    hops=hint(f,4,2);
    if(hops>64) return;
    n=hint(f,5,100000);
    degree=hint(f,6,16);
    second=hint(f,7,degree);
    layer=clamp_row_est(estimate_array_length(root,list_nth(f->args,1)));
    for(int i=0;i<hops;i++){
        double raw=layer*(i?second:degree);
        vol+=raw;
        layer=Min((double)n-rows,raw);
        rows+=layer;
    }
    rows=clamp_row_est(rows);
    r->rows=base->rows=rows;
    if(base->param_info) base->param_info->ppi_rows=rows;
    funcost=base->startup_cost+cpu_operator_cost*(vol+rows*2)+cpu_tuple_cost*rows;
    base->startup_cost=funcost-cpu_tuple_cost*rows;
    base->total_cost=funcost;
    /* add_path may free a dominated FunctionScan immediately. */
    paraminfo=base->param_info;
    disabled=base->disabled_nodes;
    if(pgadj_reach_force) r->pathlist=NIL;
    for(int mode=1;mode<=3;mode++){
        CustomPath *p;
        double start,total;
        if(pgadj_reach_force && pgadj_reach_force!=mode) continue;
        p=makeNode(CustomPath);
        p->path.pathtype=T_CustomScan;
        p->path.parent=r;
        p->path.pathtarget=r->reltarget;
        p->path.param_info=paraminfo;
        p->path.rows=rows;
        p->path.disabled_nodes=disabled;
        /* Setup plus the first degree-sized batch, then work per arc/row.
         * Ordered source VIDs reduce NODE page churn on broad layers. */
        start=.08+(mode==1 ? 0 : mode==2 ? .04 : .14);
        total=start+cpu_operator_cost*vol*(mode==3 && hops>2 ? .68 : 1.)+
            cpu_tuple_cost*rows*(mode==1 ? 1.35 : mode==2 ? .85 : .95);
        if(mode==3) total+=cpu_operator_cost*degree*.15;
        p->path.startup_cost=Min(total,start+Min(1.,degree/rows)*(total-start));
        p->path.total_cost=total;
        p->flags=CUSTOMPATH_SUPPORT_PROJECTION;
        p->custom_private=list_make4(makeInteger(mode),makeInteger(degree),
                    makeFloat(psprintf("%.6f",vol)),makeFloat(psprintf("%.6f",funcost)));
        p->methods=&paths;
        add_path(r,&p->path);
    }
}
void pgadj_reach_init(void){
    DefineCustomBoolVariable("pgadj.enable_reach_path","Plan streaming reach paths.",NULL,&enabled,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomBoolVariable("pgadj.adaptive_reach","Reprice at layer boundaries.",NULL,&pgadj_reach_adaptive,true,PGC_USERSET,0,NULL,NULL,NULL);
    DefineCustomIntVariable("pgadj.force_reach","0 automatic, 1 row, 2 batch, 3 VID ordered.",NULL,&pgadj_reach_force,0,0,3,PGC_USERSET,0,NULL,NULL,NULL);
    RegisterCustomScanMethods(&scan_methods);
    prior=set_rel_pathlist_hook;
    set_rel_pathlist_hook=consider;
}
