#pragma once

static int64 edgeHandle(ItemPointer t,int route=-1)
{
    if (!ItemPointerIsValid(t) || ItemPointerGetBlockNumber(t)==InvalidBlockNumber)
        elog(ERROR,"pgadj: invalid edge TID");
    const int64 tid=(int64(ItemPointerGetBlockNumber(t))<<BLOCK_SHIFT) | ItemPointerGetOffsetNumber(t);
    if (route<0) route=bucket(tid);
    return EDGE_TAG | (int64(route)<<STORE_SHIFT) | tid;
}

// The caller holds endpoint lifetimes and the directed pair. This row is
// private until the remaining adjacency edits succeed in the same transaction.
static int64 insertEdge(int64 src,int64 dst,int type,const GraphPlan *p,Scalar ts={},int64 eid=0)
{
    InsertRow edge={};
    edge.open("edge");
    if (eid) edge.set("eid",INT8OID,Int64GetDatum(eid));
    edge.set("src",INT8OID,Int64GetDatum(src));
    edge.set("dst",INT8OID,Int64GetDatum(dst));
    edge.set("rel_type",INT4OID,Int32GetDatum(type));
    if (p) {
        for (int i=0;i<p->nwrites;i++) edge.property(*p,p->writes[i]);
    } else edge.put(graphAtt(edge.target.rel,"ts",INT8OID),Int64GetDatum(ts.number),ts.missing);
    edge.insert();
    auto tid=edge.target.finish(edge.row);
    int64 handle=eid ? eid : edgeHandle(tid);
    pfree(tid);
    return handle;
}

// Never treat a physical position as proof of the endpoints.
static Datum edgeTypeAt(FunctionCallInfo fcinfo,bool physical)
{
    auto rel=graphRelation("edge");
    int64 key=PG_GETARG_INT64(0);
    UHeapTuple row=nullptr;
    IndexAccess path={};
    TupleTableSlot *slot=nullptr;
    if (physical) {
        slot=MakeSingleTupleTableSlot(rel->rd_att,false,rel->rd_tam_ops);
        if (graphDml::getTid(rel,edgePosition(key),slot)) row=(UHeapTuple)slot->tts_tuple;
    } else {
        if (!path.open(rel,graphAtt(rel,"eid",INT8OID),2,Int64GetDatum(key)))
            elog(ERROR,"pgadj: missing edge key UBTree");
        path.seek(Int64GetDatum(key));
        row=path.next();
    }
    int type=-1;
    if (row && DatumGetInt64(required(rel,row,graphAtt(rel,"src",INT8OID)))==PG_GETARG_INT64(1) &&
        DatumGetInt64(required(rel,row,graphAtt(rel,"dst",INT8OID)))==PG_GETARG_INT64(2))
        type=DatumGetInt32(required(rel,row,graphAtt(rel,"rel_type",INT4OID)));
    if (slot) ExecDropSingleTupleTableSlot(slot);
    path.close();
    relation_close(rel,AccessShareLock);
    if (type<0) PG_RETURN_NULL();
    PG_RETURN_INT32(type);
}
