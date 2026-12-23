/* Private Table AM. No user tuples live here. Never decode a graph page
 * using heap tuple routines, including under ANALYZE and autovacuum. */
#include "graph.h"
#include "access/multixact.h"
#include "access/tableam.h"
#include "access/relscan.h"
#include "commands/vacuum.h"
#include "storage/read_stream.h"
#include "utils/timestamp.h"
#include "pgstat.h"

#define NO_ROWS() ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),errmsg("pgadj: internal store has no SQL row access")))

static void
store_create(Relation rel,const RelFileLocator *loc,char p,TransactionId *xid,MultiXactId *mx)
{
    admin_only();
    if (p!=RELPERSISTENCE_PERMANENT) GUARD_ERROR("only logged stores are supported");
    GetHeapamTableAmRoutine()->relation_set_new_filelocator(rel,loc,p,xid,mx);
    *xid=InvalidTransactionId;
    *mx=InvalidMultiXactId;
}
static TableScanDesc
begin_scan(Relation r,Snapshot s,int n,ScanKey key,ParallelTableScanDesc ps,uint32 flags)
{
    TableScanDesc scan;
    if(!(flags & SO_TYPE_ANALYZE)) NO_ROWS();
    scan=palloc0(sizeof(TableScanDescData));
    scan->rs_rd=r;
    scan->rs_snapshot=s;
    scan->rs_flags=flags;
    elog(LOG,"pgadj maintenance analyze oid=%u auto=%d",RelationGetRelid(r),AmAutoVacuumWorkerProcess());
    return scan;
}
static void end_scan(TableScanDesc s) { pfree(s); }
static bool
analyze_block(TableScanDesc s,ReadStream *stream)
{
    Buffer b;
    /* An analyze read stream must be consumed even with no sample rows. */
    while (BufferIsValid(b=read_stream_next_buffer(stream,NULL))) {
        ReleaseBuffer(b);
        CHECK_FOR_INTERRUPTS();
    }
    return false;
}
static bool analyze_tuple(TableScanDesc s,TransactionId x,double *l,double *d,TupleTableSlot *slot) { return false; }
static void
store_vacuum(Relation r,struct VacuumParams *params,BufferAccessStrategy strategy)
{
    TimestampTz start=GetCurrentTimestamp();
    bool fx=false,mx=false;
    /* No tuple XIDs. The maintenance indexes own removal of versioned entries. */
    vac_update_relstats(r,RelationGetNumberOfBlocks(r),0,0,0,false,
                        InvalidTransactionId,InvalidMultiXactId,&fx,&mx,false);
    pgstat_report_vacuum(RelationGetRelid(r),false,0,0,start);
    elog(LOG,"pgadj maintenance vacuum oid=%u auto=%d",RelationGetRelid(r),AmAutoVacuumWorkerProcess());
}
static void
estimate(Relation r,int32 *widths,BlockNumber *pages,double *rows,double *av)
{
    *pages=RelationGetNumberOfBlocks(r); *rows=0; *av=0;
}
static bool no_toast(Relation r) { return false; }
static void no_truncate(Relation r) { NO_ROWS(); }
static void no_copy(Relation r,const RelFileLocator *loc) { NO_ROWS(); }
static void no_cluster(Relation a, Relation b, Relation c, bool sort,TransactionId old,
                       TransactionId *x,MultiXactId *m,double *t,double *v,double *d) { NO_ROWS(); }
static void no_insert(Relation r,TupleTableSlot *s,CommandId c,int o,struct BulkInsertStateData *bs) { NO_ROWS(); }
static void no_spec(Relation r,TupleTableSlot *s,CommandId c,int o,struct BulkInsertStateData *bs,uint32 token) { NO_ROWS(); }
static void no_multi(Relation r,TupleTableSlot **s,int n,CommandId c,int o,struct BulkInsertStateData *bs) { NO_ROWS(); }
static TM_Result no_del(Relation r,ItemPointer id,CommandId c,Snapshot s,Snapshot x,bool w,TM_FailureData *f,bool p) { NO_ROWS(); }
static TM_Result no_update(Relation r,ItemPointer id,TupleTableSlot *slot,CommandId c,Snapshot s,Snapshot x,
                           bool w,TM_FailureData *f,LockTupleMode *l,TU_UpdateIndexes *u) { NO_ROWS(); }
static TM_Result no_lock(Relation r,ItemPointer id,Snapshot s,TupleTableSlot *slot,CommandId c,
                         LockTupleMode m,LockWaitPolicy p,uint8 flags,TM_FailureData *f) { NO_ROWS(); }
static bool no_fetch(Relation r,ItemPointer id,Snapshot s,TupleTableSlot *slot) { NO_ROWS(); }
static struct IndexFetchTableData *no_index(Relation r) { NO_ROWS(); }
static double no_build(Relation t,Relation i,struct IndexInfo *info,bool sync,bool a,bool progress,
                       BlockNumber start,BlockNumber n,IndexBuildCallback cb,void *arg,TableScanDesc s) { NO_ROWS(); }
static void no_validate(Relation t,Relation i,struct IndexInfo *info,Snapshot s,struct ValidateIndexState *v) { NO_ROWS(); }

PG_FUNCTION_INFO_V1(pgadj_store_handler);
Datum
pgadj_store_handler(PG_FUNCTION_ARGS)
{
    static TableAmRoutine methods;
    if(!methods.type){
        methods=*GetHeapamTableAmRoutine();
        methods.relation_set_new_filelocator=store_create;
        methods.relation_estimate_size=estimate;
        methods.relation_needs_toast_table=no_toast;
        methods.scan_begin=begin_scan;
        methods.scan_end=end_scan;
        methods.scan_analyze_next_block=analyze_block;
        methods.scan_analyze_next_tuple=analyze_tuple;
        methods.relation_vacuum=store_vacuum;
        methods.relation_nontransactional_truncate=no_truncate;
        methods.relation_copy_for_cluster=no_cluster;
        methods.relation_copy_data=no_copy;
        methods.tuple_insert=no_insert;
        methods.tuple_insert_speculative=no_spec;
        methods.multi_insert=no_multi;
        methods.tuple_delete=no_del;
        methods.tuple_update=no_update;
        methods.tuple_lock=no_lock;
        methods.tuple_fetch_row_version=no_fetch;
        methods.index_fetch_begin=no_index;
        methods.index_build_range_scan=no_build;
        methods.index_validate_scan=no_validate;
    }
    PG_RETURN_POINTER(&methods);
}
