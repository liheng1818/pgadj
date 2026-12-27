using graphDml::WriteTarget;
extern "C" {
PG_FUNCTION_INFO_V1(p12_add);
Datum p12_add(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open(openFixture(RowExclusiveLock));
    auto row=target.slot();
    for (int i=0;i<4;i++) {
        row->tts_values[i]=PG_GETARG_DATUM(i);
        row->tts_isnull[i]=false;
    }
    ExecStoreVirtualTuple(row);
    ExecSimpleRelationInsert(target.estate,row,&target.part);
    PG_RETURN_POINTER(target.finish(row));
}
}
