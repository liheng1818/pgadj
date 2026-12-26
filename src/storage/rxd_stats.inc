/* Physical events, including work done by transactions that later abort.
 * No persistent SQL objects required on existing installations. */
#include "funcapi.h"

typedef enum RxdEvent {
    RX_REQUEST, RX_CACHED, RX_DIRECT, RX_MISS, RX_REFILL, RX_BITMAP, RX_EXTEND,
    RX_RETIRED, RX_REUSED, RX_EXHAUSTED, RX_INSPECTED, RX_STALE, RX_UNSAFE,
    RX_EVENTS
} RxdEvent;

#include "rxd_shared.inc"

extern bool pgadj_rxd_diagnostics;
bool pgadj_rxd_diagnostics=false;

PG_FUNCTION_INFO_V1(pgadj_rxd_stats);
Datum
pgadj_rxd_stats(PG_FUNCTION_ARGS)
{
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    RxdShared *shared;
    admin_only();
    shared=rxd_shared();
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    if(rs->setDesc->natts!=3+RX_EVENTS) GUARD_ERROR("RXD stats descriptor");
    for(unsigned i=0;i<RXD_LANES;i++){
        RxdLane *l=&shared->lanes[i];
        uint64 counts[RX_EVENTS];
        Oid db,relation;
        int64 generation;
        unsigned width;
        Datum row[3+RX_EVENTS];
        bool nulls[3+RX_EVENTS]={false};
        SpinLockAcquire(&l->mutex);
        db=l->db;
        relation=l->relation;
        generation=l->generation;
        width=l->width;
        memcpy(counts,l->events,sizeof(counts));
        SpinLockRelease(&l->mutex);
        if(db!=MyDatabaseId) continue;
        row[0]=ObjectIdGetDatum(relation);
        row[1]=Int64GetDatum(generation);
        row[2]=Int32GetDatum(width);
        for(int j=0;j<RX_EVENTS;j++) row[3+j]=Int64GetDatum(counts[j]);
        tuplestore_putvalues(rs->setResult,rs->setDesc,row,nulls);
    }
    PG_RETURN_NULL();
}
