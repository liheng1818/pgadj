#include "match_api.h"
#include <new>
// The application-facing entry point. Only bound plans reach the executor.
extern "C" {
PG_FUNCTION_INFO_V1(p3_cypher);
PG_FUNCTION_INFO_V1(p4_cypher);
}

namespace {
#include "match_scan.h"

static Result *execute_graph(FunctionCallInfo fcinfo,MemoryContext context,TupleDesc desc,bool physical)
{
    auto out=static_cast<Result*>(MemoryContextAllocZero(context,sizeof(Result)));
    out->context=context;
    Mapping mapping=graphMapping(PG_GETARG_DATUM(0),physical);
    GraphPlan p;
    og_bind(text_to_cstring(PG_GETARG_TEXT_P(1)),&mapping,&p);
    if (desc->natts!=(p.ncols ? p.ncols : 1))
        elog(ERROR,"pgadj: RETURN column count differs from record definition");
    resolve_parameters(p,PG_GETARG_DATUM(2));
    if (p.action==NEW_NODE) {
        checkGraphWriter();
        Native meta={p,desc,*out};
        meta.metadata();
        if (!p.native && p.nwrites) p.writes[0].input=p.value;
        VertexInsert vertices={};
        for (int i=0;i<p.repeat;i++) {
            CHECK_FOR_INTERRUPTS();
            int64 key=vertices.reserve(p.key);
            vertices.create(p,key,physical ? nullptr : mapping.vertex,1,desc,out,mapping.vertex);
        }
        return out;
    }
    if (p.action==READ_GRAPH && p.native)
        elog(ERROR,"pgadj: unsupported read shape outside GraphMatch");
    if (p.action!=READ_GRAPH) {
        if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: SPI_connect failed");
    }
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
    if (p.action!=READ_GRAPH) {
        if (SPI_finish()<0) elog(ERROR,"pgadj: SPI_finish failed");
    }
    return out;
}

namespace { struct CypherResult {
    MatchScan *scan;
    Result *other;
}; }

static void closeScan(Datum ptr)
{
    ((MatchScan*)DatumGetPointer(ptr))->close();
}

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
            RegisterExprContextCallback(rs->econtext,closeScan,PointerGetDatum(c->scan));
            c->scan->start(p,ctx->tuple_desc,PG_GETARG_DATUM(0),PG_GETARG_DATUM(2));
        } else c->other=execute_graph(fcinfo,ctx->multi_call_memory_ctx,ctx->tuple_desc,physical);
        MemoryContextSwitchTo(old);
    }
    FuncCallContext *ctx=per_MultiFuncCall(fcinfo);
    auto c=static_cast<CypherResult*>(ctx->user_fctx);
    Row *row=c->scan ? c->scan->next() :
        ctx->call_cntr<uint32(c->other->size) ? &c->other->rows[ctx->call_cntr] : nullptr;
    if (!row) {
        if (c->scan) {
            UnregisterExprContextCallback(rs->econtext,closeScan,PointerGetDatum(c->scan));
            c->scan->close();
        }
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
