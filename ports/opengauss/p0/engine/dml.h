#pragma once
#include "storage/buf/bufmgr.h"

// Shared by real storage writes and the P1-2 transactional regression suite.
// Relation is already locked by the caller. Retain the lock until xact end.
namespace graphDml {
inline bool getTid(Relation rel,ItemPointerData tid,TupleTableSlot *slot,Snapshot view=GetActiveSnapshot())
{
    if (!ItemPointerIsValid(&tid) ||
        ItemPointerGetBlockNumber(&tid)>=RelationGetNumberOfBlocks(rel)) return false;
    alignas(8) char bytes[BLCKSZ];
    UHeapTupleData tuple={};
    tuple.t_bucketId=InvalidBktId;
    tuple.disk_tuple=(UHeapDiskTuple)bytes;
    return UHeapFetchRow(rel,&tid,view,slot,&tuple);
}

struct WriteTarget {
    Relation rel;
    EState *estate;
    MemoryContext caller;
    FakeRelationPartition part;

    void open(Relation relation)
    {
        PreventCommandIfReadOnly("pgadj write");
        rel=relation;
        if (rel->rd_rel->relkind!=RELKIND_RELATION || RELATION_IS_PARTITIONED(rel) || rel->trigdesc ||
            rel->rd_rlsdesc || rel->rd_tam_ops!=TableAmUstore || rel->rd_rules)
            elog(ERROR,"pgadj: unsupported write target");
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
        if (!ItemPointerIsValid(&tid)) elog(ERROR,"pgadj: missing write TID");
        close();
        auto result=(ItemPointer)palloc(sizeof(tid));
        *result=tid;
        return result;
    }
};

inline void lockTuple(WriteTarget &target,ItemPointerData tid)
{
    alignas(8) char data[MaxPossibleUHeapTupleSize+sizeof(UHeapDiskTupleData)]={};
    UHeapTupleData tuple={};
    tuple.disk_tuple=(UHeapDiskTuple)data;
    tuple.ctid=tid;
    Buffer buf=InvalidBuffer;
    TM_FailureData failure={};
    TM_Result res=tableam_tuple_lock(target.rel,&tuple,&buf,target.estate->es_output_cid,
        LockTupleExclusive,LockWaitBlock,&failure,target.estate->es_snapshot==SnapshotSelf,false,false,target.estate->es_snapshot,&tid,false);
    if (BufferIsValid(buf)) ReleaseBuffer(buf);
    if (res!=TM_Ok)
        ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),errmsg("pgadj: binding changed")));
}

inline void update(WriteTarget &target,TupleTableSlot *old,TupleTableSlot *row)
{
    EPQState epq={};
    EvalPlanQualInit(&epq,target.estate,nullptr,NIL,-1);
    EvalPlanQualSetSlot(&epq,row);
    ExecSimpleRelationUpdate(target.estate,&epq,old,row,&target.part);
    EvalPlanQualEnd(&epq);
}
}
