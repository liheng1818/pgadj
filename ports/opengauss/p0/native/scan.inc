#include "access/genam.h"
#include "catalog/pg_am.h"
#include "utils/fmgroids.h"
#include "storage/buf/bufmgr.h"

namespace native12 {
inline TupleTableSlot *makeSlot(Relation rel)
{
    return MakeSingleTupleTableSlot(RelationGetDescr(rel),false,rel->rd_tam_ops);
}

inline bool getTid(Relation rel,ItemPointerData tid,TupleTableSlot *slot)
{
    if (!ItemPointerIsValid(&tid) ||
        ItemPointerGetBlockNumber(&tid)>=RelationGetNumberOfBlocks(rel)) return false;
    alignas(8) char bytes[BLCKSZ];
    UHeapTupleData tuple={};
    tuple.t_bucketId=InvalidBktId;
    tuple.disk_tuple=(UHeapDiskTuple)bytes;
    return UHeapFetchRow(rel,&tid,GetActiveSnapshot(),slot,&tuple);
}

static void collect(StringInfo result,Relation r,UHeapTuple row,const char *label)
{
    bool missing;
    Datum kid=uheap_getattr(row,1,r->rd_att,&missing);
    if (missing) elog(ERROR,"missing key");
    if (*label) {
        Datum list=uheap_getattr(row,4,r->rd_att,&missing);
        if (missing) return;
        Datum *items;
        bool *nulls;
        int count;
        deconstruct_array(DatumGetArrayTypeP(list),TEXTOID,-1,false,'i',&items,&nulls,&count);
        bool found=false;
        for (int i=0;i<count;i++)
            if (!nulls[i] && !strcmp(TextDatumGetCString(items[i]),label)) found=true;
        if (!found) return;
    }
    appendStringInfo(result,"%s" INT64_FORMAT,result->len ? "," : "",DatumGetInt64(kid));
}
}

extern "C" {
// Mode 0 = scan, 1 = key equality, 2 = score equality, 3 = score lower bound.
PG_FUNCTION_INFO_V1(p12_seek);
Datum p12_seek(PG_FUNCTION_ARGS)
{
    Relation r=openFixture();
    Snapshot snap=GetActiveSnapshot();
    int mode=PG_GETARG_INT32(0);
    char *label=text_to_cstring(PG_GETARG_TEXT_PP(2));
    StringInfoData result;
    initStringInfo(&result);
    if (mode==0) {
        auto scan=tableam_scan_begin(r,snap,0,nullptr);
        while (auto t=tableam_scan_getnexttuple(scan,ForwardScanDirection))
            collect(&result,r,(UHeapTuple)t,label);
        tableam_scan_end(scan);
    } else {
        if (mode<1 || mode>3) elog(ERROR,"invalid scan mode");
        auto idx=index_open(tableId(mode==1 ? "vertex_pkey" : "by_score"),AccessShareLock);
        if (idx->rd_rel->relam!=UBTREE_AM_OID || idx->rd_index->indrelid!=RelationGetRelid(r) ||
            idx->rd_index->indkey.values[0]!=(mode==1 ? 1 : 2)) elog(ERROR,"incorrect UBTree");
        ScanKeyData key;
        ScanKeyInit(&key,1,mode==3 ? BTGreaterEqualStrategyNumber : BTEqualStrategyNumber,
                    mode==3 ? F_INT8GE : F_INT8EQ,PG_GETARG_DATUM(1));
        auto scan=index_beginscan(r,idx,snap,1,0);
        index_rescan(scan,&key,1,nullptr,0);
        while (auto t=index_getnext(scan,ForwardScanDirection))
            collect(&result,r,(UHeapTuple)t,label);
        index_endscan(scan);
        index_close(idx,AccessShareLock);
    }
    relation_close(r,AccessShareLock);
    PG_RETURN_TEXT_P(cstring_to_text(result.data));
}

PG_FUNCTION_INFO_V1(p12_payload);
Datum p12_payload(PG_FUNCTION_ARGS)
{
    Relation r=openFixture();
    TupleTableSlot *slot=makeSlot(r);
    text *result=nullptr;
    if (getTid(r,*(ItemPointer)PG_GETARG_POINTER(0),slot)) {
        bool missing;
        Datum key=tableam_tslot_getattr(slot,1,&missing);
        if (!missing && DatumGetInt64(key)==PG_GETARG_INT64(1)) {
            Datum val=tableam_tslot_getattr(slot,3,&missing);
            if (!missing) result=DatumGetTextPCopy(val);
        }
    }
    ExecDropSingleTupleTableSlot(slot);
    relation_close(r,AccessShareLock);
    if (!result) PG_RETURN_NULL();
    PG_RETURN_TEXT_P(result);
}
}
