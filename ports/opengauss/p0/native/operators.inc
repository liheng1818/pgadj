#include "executor/instrument.h"
#include "nodes/makefuncs.h"
#include "parser/parse_oper.h"
#include "utils/tuplesort.h"
#include "utils/hsearch.h"

namespace native12 {
struct P12Group {
    int64 key;
    Datum count;
    Datum sum;
};
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_groups);
Datum p12_groups(PG_FUNCTION_ARGS)
{
    requireAdmin();
    int rows=PG_GETARG_INT32(0),kb=PG_GETARG_INT32(1);
    if (rows<0 || rows>1000000 || kb<128 || kb>16384) elog(ERROR,"invalid operator limits");
    auto estate=CreateExecutorState();
    auto caller=MemoryContextSwitchTo(estate->es_query_cxt);
    auto context=GetPerTupleExprContext(estate);
    auto desc=CreateTemplateTupleDesc(1,false);
    TupleDescInitEntry(desc,1,"v",INT8OID,-1,0);
    auto slot=ExecInitExtraTupleSlot(estate);
    ExecSetSlotDescriptor(slot,desc);
    context->ecxt_scantuple=slot;
    // The same compiled expression is evaluated on every input, including NULL.
    auto args=list_make2(makeVar(1,1,INT8OID,-1,InvalidOid,0),
        makeConst(INT8OID,-1,InvalidOid,8,Int64GetDatum(17),false,true));
    auto mod=makeFuncExpr(F_INT8MOD,INT8OID,args,InvalidOid,InvalidOid,COERCE_EXPLICIT_CALL);
    auto expr=ExecPrepareExpr((Expr*)mod,estate);
    HASHCTL ctl={};
    ctl.keysize=sizeof(int64);
    ctl.entrysize=sizeof(P12Group);
    ctl.hcxt=estate->es_query_cxt;
    // At most 17 groups. Only the sort grows with input cardinality.
    auto groups=hash_create("pgadj_p12 groups",17,&ctl,HASH_CONTEXT|HASH_ELEM|HASH_BLOBS);
    Oid less;
    get_sort_group_operators(INT8OID,true,false,false,&less,nullptr,nullptr,nullptr);
    auto sorter=tuplesort_begin_datum(INT8OID,less,InvalidOid,false,kb,false);
    FmgrInfo inc,add;
    fmgr_info(F_INT8INC,&inc);
    fmgr_info(F_INT8PL,&add);
    for (int i=1;i<=rows;++i) {
        if ((i&1023)==0) CHECK_FOR_INTERRUPTS();
        ResetExprContext(context);
        ExecClearTuple(slot);
        slot->tts_values[0]=Int64GetDatum(i);
        slot->tts_isnull[0]=(i%11==0);
        ExecStoreVirtualTuple(slot);
        bool missing;
        Datum d=ExecEvalExprSwitchContext(expr,context,&missing);
        tuplesort_putdatum(sorter,d,missing);
        if (missing) continue;
        int64 key=DatumGetInt64(d);
        bool found;
        auto item=(P12Group*)hash_search(groups,&key,HASH_ENTER,&found);
        if (!found) item->count=item->sum=Int64GetDatum(0);
        item->count=FunctionCall1(&inc,item->count);
        item->sum=FunctionCall2(&add,item->sum,slot->tts_values[0]);
    }
    tuplesort_performsort(sorter);
    int method,space;
    long used;
    tuplesort_get_stats(sorter,&method,&space,&used);
    StringInfoData out;
    initStringInfo(&out);
    appendStringInfo(&out,"%s;%ld;",space==SORT_IN_DISK ? "disk" : "memory",used);
    bool missing;
    Datum d;
    int64 prior=-1,count=0,nulls=0,seen=0;
    while (tuplesort_getdatum(sorter,true,&d,&missing)) {
        ++seen;
        if (missing) { ++nulls; continue; }
        int64 key=DatumGetInt64(d);
        if (nulls || key<prior) elog(ERROR,"wrong sort order");
        if (key!=prior) {
            if (count) elog(ERROR,"incomplete group");
            auto item=(P12Group*)hash_search(groups,&key,HASH_FIND,nullptr);
            if (!item) elog(ERROR,"missing group");
            count=DatumGetInt64(item->count);
            appendStringInfo(&out,INT64_FORMAT "," INT64_FORMAT "," INT64_FORMAT ";",
                             key,count,DatumGetInt64(item->sum));
            prior=key;
        }
        --count;
    }
    if (count || seen!=rows) elog(ERROR,"wrong group size");
    appendStringInfo(&out,INT64_FORMAT,nulls);
    tuplesort_end(sorter);
    hash_destroy(groups);
    ExecResetTupleTable(estate->es_tupleTable,false);
    MemoryContextSwitchTo(caller);
    auto result=cstring_to_text(out.data);
    FreeExecutorState(estate);
    PG_RETURN_TEXT_P(result);
}
}
