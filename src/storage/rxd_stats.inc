/* Physical events, including work done by transactions that later abort.
 * No persistent SQL objects required on existing installations. */
#include "funcapi.h"

typedef enum RxdEvent {
    RX_REQUEST, RX_CACHED, RX_DIRECT, RX_MISS, RX_REFILL, RX_BITMAP, RX_EXTEND,
    RX_RETIRED, RX_REUSED, RX_EXHAUSTED, RX_INSPECTED, RX_STALE, RX_UNSAFE,
    RX_EVENTS
} RxdEvent;

typedef struct RxdLane {
    Oid db,relation;
    int64 generation;
    unsigned width;
    uint64 events[RX_EVENTS];
} RxdLane;

#define RXD_LANES 1024
static RxdLane lanes[RXD_LANES];
extern bool pgadj_rxd_diagnostics;
bool pgadj_rxd_diagnostics=false;

static RxdLane *
rxd_lane(Pool *p,unsigned k)
{
    Oid oid=RelationGetRelid(p->r);
    RxdLane *l=&lanes[(oid*31U+MyDatabaseId*17U+k)%RXD_LANES];
    if(l->db!=MyDatabaseId || l->relation!=oid ||
       l->generation!=p->meta.generation || l->width!=classes[k])
        *l=(RxdLane){.db=MyDatabaseId,.relation=oid,
                     .generation=p->meta.generation,.width=classes[k]};
    return l;
}

static void
rxd_count(Pool *p,unsigned k,RxdEvent event,uint64 n)
{
    rxd_lane(p,k)->events[event]+=n;
}

PG_FUNCTION_INFO_V1(pgadj_rxd_stats);
Datum
pgadj_rxd_stats(PG_FUNCTION_ARGS)
{
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    admin_only();
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    if(rs->setDesc->natts!=3+RX_EVENTS) GUARD_ERROR("RXD stats descriptor");
    for(unsigned i=0;i<RXD_LANES;i++){
        RxdLane *l=&lanes[i];
        Datum row[3+RX_EVENTS];
        bool nulls[3+RX_EVENTS]={false};
        if(l->db!=MyDatabaseId) continue;
        row[0]=ObjectIdGetDatum(l->relation);
        row[1]=Int64GetDatum(l->generation);
        row[2]=Int32GetDatum(l->width);
        for(int j=0;j<RX_EVENTS;j++) row[3+j]=Int64GetDatum(l->events[j]);
        tuplestore_putvalues(rs->setResult,rs->setDesc,row,nulls);
    }
    PG_RETURN_NULL();
}
