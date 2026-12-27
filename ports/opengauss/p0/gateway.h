#include "match_api.h"
#include <new>
// The application-facing entry point. Only bound plans reach the executor.
extern "C" {
PG_FUNCTION_INFO_V1(p3_cypher);
PG_FUNCTION_INFO_V1(p4_cypher);
}

namespace {
static void resolve_parameters(GraphPlan &p,Datum json)
{
    Oid type=3802; // jsonb
    Query params;
    params.run(p.native ?
        "SELECT key,jsonb_typeof(value),$1->>key,value::text FROM jsonb_each($1)" :
        "SELECT key,jsonb_typeof(value),value::text FROM jsonb_each($1)",true,1,&type,&json);
    auto resolve=[&](Input &v) {
        if (!v.param) return;
        for (uint32 i=0;i<params.count;i++) {
            if (strcmp(params.string(1,i),v.param)) continue;
            v.null_value=!strcmp(params.string(2,i),"null");
            if (!v.null_value) {
                v.text=pstrdup(params.string(3,i));
                v.json=pstrdup(params.string(4,i));
            }
            return;
        }
        elog(ERROR,"pgadj: missing parameter $%s",v.param);
    };
    if (p.native) {
        for (int i=0;i<p.ntests;i++) resolve(p.tests[i].input);
        for (int i=0;i<p.nwrites;i++) resolve(p.writes[i].input);
    }
    Input *inputs[]={&p.key,&p.peer,&p.value,&p.eid,&p.limit,&p.filter};
    for (auto input:inputs) {
        if (!input->param || (p.native && input==&p.value)) continue;
        uint32 i=0;
        for (;i<params.count;i++) if (!strcmp(params.string(1,i),input->param)) break;
        if (i<params.count && p.physical_edges && input==&p.value &&
            !strcmp(params.string(2,i),"null")) {
            p.native=1;
            p.writes[0].input.null_value=1;
            continue;
        }
        if (i==params.count || strcmp(params.string(2,i),"number"))
            elog(ERROR,"pgadj: missing or non-integer parameter $%s",input->param);
        char *value=params.string(3,i), *end=nullptr;
        errno=0;
        input->literal=strtoll(value,&end,10);
        if (errno || end==value || *end)
            elog(ERROR,"pgadj: expected bigint for $%s",input->param);
    }
    params.clear();
    if (p.limit.set && p.limit.literal<0) elog(ERROR,"pgadj: negative LIMIT");
    if (p.eid.set && p.eid.literal<1) elog(ERROR,"pgadj: invalid eid");
}

#include "match_scan.h"

static Result *execute_graph(FunctionCallInfo fcinfo,MemoryContext context,TupleDesc desc,bool physical)
{
    auto out=static_cast<Result*>(MemoryContextAllocZero(context,sizeof(Result)));
    out->context=context;
    if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: SPI_connect failed");
    Oid type=25;
    Datum graph=PG_GETARG_DATUM(0);
    Query catalog;
    catalog.run("SELECT vertex_label,edge_label,rel_type::bigint FROM pgadj_p0.graph_mapping "
                "WHERE graph_name=$1",true,1,&type,&graph);
    if (catalog.count!=1) elog(ERROR,"pgadj: unknown graph");
    Mapping mapping={catalog.string(1),catalog.string(2),int(catalog.field(3).number),physical};
    GraphPlan p;
    og_bind(text_to_cstring(PG_GETARG_TEXT_P(1)),&mapping,&p);
    catalog.clear();
    if (desc->natts!=(p.ncols ? p.ncols : 1))
        elog(ERROR,"pgadj: RETURN column count differs from record definition");
    resolve_parameters(p,PG_GETARG_DATUM(2));
    if (p.native) {
        Native exec={p,desc,*out};
        exec.execute();
        if (SPI_finish()<0) elog(ERROR,"pgadj: SPI_finish failed");
        return out;
    }
    for (int i=0;i<desc->natts;i++)
        if (TupleDescAttr(desc,i)->atttypid!=INT8_TYPE || TupleDescAttr(desc,i)->attisdropped)
            elog(ERROR,"pgadj: expected bigint result columns");
    out->plan=&p;
    out->limit=p.limit.set ? p.limit.literal : -1;
    if (p.action==READ_GRAPH) execute_read(p,mapping.reltype,*out);
    else execute_write(p,mapping.reltype,*out);
    out->finish();
    out->plan=nullptr;
    if (SPI_finish()<0) elog(ERROR,"pgadj: SPI_finish failed");
    return out;
}

namespace { struct CypherResult {
    MatchScan *scan;
    Result *other;
}; }

static Datum cypher_entry(FunctionCallInfo fcinfo,bool physical)
{
    auto *rs=reinterpret_cast<ReturnSetInfo*>(fcinfo->resultinfo);
    if (!rs || rs->type!=T_ReturnSetInfo || !rs->expectedDesc || !(rs->allowedModes&SFRM_ValuePerCall))
        elog(ERROR,"pgadj: use FROM pgadj.cypher(...) AS t(... bigint)");
    if (!fcinfo->flinfo->fn_extra) {
        FuncCallContext *ctx=init_MultiFuncCall(fcinfo);
        ctx->tuple_desc=BlessTupleDesc(rs->expectedDesc);
        MemoryContext old=MemoryContextSwitchTo(ctx->multi_call_memory_ctx);
        auto c=(CypherResult*)palloc0(sizeof(CypherResult));
        ctx->user_fctx=c;
        auto p=physical ? og_match(text_to_cstring(PG_GETARG_TEXT_P(1))) : nullptr;
        if (p) {
            c->scan=(MatchScan*)palloc0(sizeof(MatchScan));
            c->scan->start(p,ctx->tuple_desc,PG_GETARG_DATUM(0),PG_GETARG_DATUM(2));
        } else c->other=execute_graph(fcinfo,ctx->multi_call_memory_ctx,ctx->tuple_desc,physical);
        MemoryContextSwitchTo(old);
    }
    FuncCallContext *ctx=per_MultiFuncCall(fcinfo);
    auto c=static_cast<CypherResult*>(ctx->user_fctx);
    Row *row=c->scan ? c->scan->next() :
        ctx->call_cntr<uint32(c->other->size) ? &c->other->rows[ctx->call_cntr] : nullptr;
    if (!row) {
        end_MultiFuncCall(fcinfo,ctx);
        rs->isDone=ExprEndResult;
        PG_RETURN_NULL();
    }
    ++ctx->call_cntr;
    rs->isDone=ExprMultipleResult;
    auto tuple=heap_form_tuple(ctx->tuple_desc,row->data,row->missing);
    PG_RETURN_DATUM(heap_copy_tuple_as_datum(tuple,ctx->tuple_desc));
}

}
extern "C" Datum p3_cypher(PG_FUNCTION_ARGS) { return cypher_entry(fcinfo,false); }
extern "C" Datum p4_cypher(PG_FUNCTION_ARGS) { return cypher_entry(fcinfo,true); }
