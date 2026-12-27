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
    graphDml::lockTuple(target,tid);
    return row;
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_change);
Datum p12_change(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open(openFixture(RowExclusiveLock));
    auto old=lockedRow(target,*(ItemPointer)PG_GETARG_POINTER(0),PG_GETARG_INT64(1));
    auto row=target.slot();
    for (int i=0;i<4;i++) {
        if (i==1 || i==2) {
            row->tts_values[i]=PG_GETARG_DATUM(i+1);
            row->tts_isnull[i]=false;
        } else row->tts_values[i]=tableam_tslot_getattr(old,i+1,&row->tts_isnull[i]);
    }
    ExecStoreVirtualTuple(row);
    graphDml::update(target,old,row);
    PG_RETURN_POINTER(target.finish(row));
}

PG_FUNCTION_INFO_V1(p12_remove);
Datum p12_remove(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open(openFixture(RowExclusiveLock));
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
