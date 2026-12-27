#include "utils/jsonb.h"
#include "utils/syscache.h"
#include "utils/array.h"

namespace native12 {
// Round trip through the actual destination column type, without SQL casts.
static Datum decode(JsonbValue &v, Oid type, int32 typmod)
{
    if (type==JSONBOID)
        return JsonbGetDatum(JsonbValueToJsonb(&v));
    if (type==INT4ARRAYOID) {
        if (v.type!=jbvBinary || !JsonbSuperHeaderIsArray(v.binary.data))
            elog(ERROR,"expected integer array");
        JsonbIterator *iter=JsonbIteratorInit(v.binary.data);
        JsonbValue item;
        JsonbIteratorNext(&iter,&item,true);
        int len=item.array.nElems, lower=1;
        if (!len) return PointerGetDatum(construct_empty_array(INT4OID));
        auto cells=(Datum*)palloc0(sizeof(Datum)*len);
        auto missing=(bool*)palloc0(sizeof(bool)*len);
        for (int i=0;i<len;i++) {
            if (JsonbIteratorNext(&iter,&item,true)!=WJB_ELEM) elog(ERROR,"expected item");
            missing[i]=item.type==jbvNull;
            if (!missing[i]) cells[i]=decode(item,INT4OID,-1);
        }
        return PointerGetDatum(construct_md_array(cells,missing,1,&len,&lower,INT4OID,4,true,'i'));
    }
    char *str=nullptr;
    switch (v.type) {
        case jbvString: str=pnstrdup(v.string.val,v.string.len); break;
        case jbvNumeric: str=DatumGetCString(DirectFunctionCall1(numeric_out,NumericGetDatum(v.numeric))); break;
        case jbvBool: str=pstrdup(v.boolean ? "true" : "false"); break;
        default: elog(ERROR,"expected scalar");
    }
    Oid input,param;
    getTypeInputInfo(type,&input,&param);
    return OidInputFunctionCall(input,str,param,typmod);
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_params);
Datum p12_params(PG_FUNCTION_ARGS)
{
    requireAdmin();
    auto rel=relation_open(tableId("kinds"),AccessShareLock);
    auto json=PG_GETARG_JSONB(0);
    if (!JB_ROOT_IS_OBJECT(json)) elog(ERROR,"expected parameter object");
    JsonbIterator *iter=JsonbIteratorInit(VARDATA(json));
    JsonbValue value;
    StringInfoData out;
    initStringInfo(&out);
    int token;
    while ((token=JsonbIteratorNext(&iter,&value,true))!=WJB_DONE) {
        if (token!=WJB_KEY) continue;
        auto name=pnstrdup(value.string.val,value.string.len);
        int att=get_attnum(RelationGetRelid(rel),name);
        if (att<=0) elog(ERROR,"unknown column");
        auto a=TupleDescAttr(rel->rd_att,att-1);
        HeapTuple t=SearchSysCache1(TYPEOID,ObjectIdGetDatum(a->atttypid));
        if (!HeapTupleIsValid(t)) elog(ERROR,"unknown type");
        ReleaseSysCache(t);
        if (JsonbIteratorNext(&iter,&value,true)!=WJB_VALUE) elog(ERROR,"missing value");
        if (value.type==jbvNull) appendStringInfo(&out,"%s=NULL;",name);
        else {
            Oid output;
            bool var;
            getTypeOutputInfo(a->atttypid,&output,&var);
            Datum d=decode(value,a->atttypid,a->atttypmod);
            appendStringInfo(&out,"%s=%s;",name,OidOutputFunctionCall(output,d));
        }
    }
    relation_close(rel,AccessShareLock);
    PG_RETURN_TEXT_P(cstring_to_text(out.data));
}
}
