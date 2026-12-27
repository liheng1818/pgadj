namespace native12 {
// Use openGauss' simple executor on a plain, unpartitioned Ustore fixture.
// The caller owns the transaction and the active snapshot.
struct WriteTarget {
    Relation rel;
    EState *estate;
    MemoryContext caller;
    FakeRelationPartition part;

    void open()
    {
        PreventCommandIfReadOnly("pgadj_p12 write");
        rel=openFixture(RowExclusiveLock);
        if (rel->rd_rel->relkind!=RELKIND_RELATION || RELATION_IS_PARTITIONED(rel) || rel->trigdesc)
            elog(ERROR,"pgadj_p12: unsupported write target");
        estate=CreateExecutorState();
        caller=MemoryContextSwitchTo(estate->es_query_cxt);
        auto rte=makeNode(RangeTblEntry);
        rte->rtekind=RTE_RELATION;
        rte->relid=RelationGetRelid(rel);
        rte->relkind=rel->rd_rel->relkind;
        estate->es_range_table=list_make1(rte);
        auto info=makeNode(ResultRelInfo);
        InitResultRelInfo(info,rel,1,0);
        estate->es_result_relation_info=estate->es_result_relations=info;
        estate->es_num_result_relations=1;
        estate->es_snapshot=GetActiveSnapshot();
        estate->es_output_cid=GetCurrentCommandId(true);
        ExecOpenIndices(info,false);
    }

    TupleTableSlot *slot()
    {
        auto out=ExecInitExtraTupleSlot(estate,rel->rd_tam_ops);
        ExecSetSlotDescriptor(out,RelationGetDescr(rel));
        return out;
    }

    void close()
    {
        ExecCloseIndices(estate->es_result_relation_info);
        ExecResetTupleTable(estate->es_tupleTable,false);
        MemoryContextSwitchTo(caller);
        FreeExecutorState(estate);
        relation_close(rel,NoLock);
    }

    ItemPointer finish(TupleTableSlot *row)
    {
        ItemPointerData tid=*tableam_tops_get_t_self(rel,row->tts_tuple);
        if (!ItemPointerIsValid(&tid)) elog(ERROR,"pgadj_p12: missing write TID");
        close();
        auto result=(ItemPointer)palloc(sizeof(tid));
        *result=tid;
        return result;
    }
};
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_add);
Datum p12_add(PG_FUNCTION_ARGS)
{
    WriteTarget target={};
    target.open();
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
