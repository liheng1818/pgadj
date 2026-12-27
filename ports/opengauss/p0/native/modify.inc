namespace native12 {
// A stale binding must fail before any graph changes. Never chase the new
// address with an outer statement's snapshot or update a different owner.
static TupleTableSlot *lockedRow(WriteTarget &target,ItemPointerData tid,int64 owner)
{
    auto row=target.slot();
    bool missing;
    if (!getTid(target.rel,tid,row) ||
        DatumGetInt64(tableam_tslot_getattr(row,1,&missing))!=owner || missing)
        elog(ERROR,"pgadj_p12: stale owner");
    alignas(8) char data[MaxPossibleUHeapTupleSize+sizeof(UHeapDiskTupleData)]={};
    UHeapTupleData tuple={};
    tuple.disk_tuple=(UHeapDiskTuple)data;
    tuple.ctid=tid;
    Buffer buf=InvalidBuffer;
    TM_FailureData failure={};
    TM_Result res=tableam_tuple_lock(target.rel,&tuple,&buf,target.estate->es_output_cid,
        LockTupleExclusive,LockWaitBlock,&failure,false,false,false,target.estate->es_snapshot,&tid,false);
    if (BufferIsValid(buf)) ReleaseBuffer(buf);
    if (res!=TM_Ok)
        ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),errmsg("pgadj_p12: binding changed")));
    return row;
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_change);
Datum p12_change(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open();
    auto old=lockedRow(target,*(ItemPointer)PG_GETARG_POINTER(0),PG_GETARG_INT64(1));
    auto row=target.slot();
    for (int i=0;i<4;i++) {
        if (i==1 || i==2) {
            row->tts_values[i]=PG_GETARG_DATUM(i+1);
            row->tts_isnull[i]=false;
        } else row->tts_values[i]=tableam_tslot_getattr(old,i+1,&row->tts_isnull[i]);
    }
    ExecStoreVirtualTuple(row);
    EPQState epq={};
    EvalPlanQualInit(&epq,target.estate,nullptr,NIL,-1);
    EvalPlanQualSetSlot(&epq,row);
    ExecSimpleRelationUpdate(target.estate,&epq,old,row,&target.part);
    EvalPlanQualEnd(&epq);
    PG_RETURN_POINTER(target.finish(row));
}

PG_FUNCTION_INFO_V1(p12_remove);
Datum p12_remove(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open();
    auto old=lockedRow(target,*(ItemPointer)PG_GETARG_POINTER(0),PG_GETARG_INT64(1));
    EPQState epq={};
    EvalPlanQualInit(&epq,target.estate,nullptr,NIL,-1);
    EvalPlanQualSetSlot(&epq,old);
    ExecSimpleRelationDelete(target.estate,&epq,old,&target.part);
    EvalPlanQualEnd(&epq);
    target.close();
    PG_RETURN_BOOL(true);
}
}
