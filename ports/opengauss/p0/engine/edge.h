#pragma once

static int64 edgeHandle(ItemPointer t,int route=-1)
{
    if (!ItemPointerIsValid(t) || ItemPointerGetBlockNumber(t)==InvalidBlockNumber)
        elog(ERROR,"pgadj: invalid edge TID");
    const int64 tid=(int64(ItemPointerGetBlockNumber(t))<<BLOCK_SHIFT) | ItemPointerGetOffsetNumber(t);
    if (route<0) route=bucket(tid);
    return EDGE_TAG | (int64(route)<<STORE_SHIFT) | tid;
}

// Never treat a physical position as proof of the endpoints.
static Datum edgeTypeAt(FunctionCallInfo fcinfo)
{
    auto rel=graphRelation("edge");
    int64 key=PG_GETARG_INT64(0);
    UHeapTuple row=nullptr;
    auto slot=MakeSingleTupleTableSlot(rel->rd_att,false,rel->rd_tam_ops);
    if (graphDml::getTid(rel,edgePosition(key),slot)) row=(UHeapTuple)slot->tts_tuple;
    int type=-1;
    if (row && DatumGetInt64(required(rel,row,graphAtt(rel,"src",INT8OID)))==PG_GETARG_INT64(1) &&
        DatumGetInt64(required(rel,row,graphAtt(rel,"dst",INT8OID)))==PG_GETARG_INT64(2))
        type=DatumGetInt32(required(rel,row,graphAtt(rel,"rel_type",INT4OID)));
    if (slot) ExecDropSingleTupleTableSlot(slot);

    relation_close(rel,AccessShareLock);
    if (type<0) PG_RETURN_NULL();
    PG_RETURN_INT32(type);
}
