/* One bounded, disposable set of hint queues per postmaster. No pointers
 * into backend memory, no locks held across SPI, buffer access or WAL.
 * A hash collision can evict hints, never grant ownership of a slot. */
#include "storage/dsm_registry.h"
#include "storage/spin.h"

#define RXD_BATCH 64
#define RXD_LOW_WATER 16
#define RXD_REVISIT 32
#define RXD_LANES 4096
typedef struct RxdCursor {
    uint64 retired;
    int64 block;
    int32 cell;
    unsigned batches;
} RxdCursor;
typedef struct RxdBatch {
    RxdCursor cursor;
    unsigned n;
    ItemPointerData tids[RXD_BATCH+RXD_LOW_WATER];
} RxdBatch;

typedef struct RxdLane {
    slock_t mutex;
    Oid db,relation;
    int64 generation;
    unsigned width;
    uint64 events[RX_EVENTS];
    uint64 incarnation;
    BlockNumber spare;
    unsigned bypass;
    bool filling,drain;
    RxdBatch batch;
} RxdLane;
typedef struct RxdShared {
    RxdLane lanes[RXD_LANES];
} RxdShared;

static void
rxd_init(void *mem)
{
    RxdShared *s=mem;
    memset(s,0,sizeof(*s));
    for(unsigned i=0;i<RXD_LANES;i++) SpinLockInit(&s->lanes[i].mutex);
}

static RxdShared *
rxd_shared(void)
{
    static RxdShared *shared;
    if(!shared){
        bool found;
        shared=GetNamedDSMSegment("pgadj.rxd.2",sizeof(*shared),rxd_init,&found);
    }
    return shared;
}

/* Returned locked. Never call code that can throw before releasing it. */
static RxdLane *
rxd_lock(Pool *p,unsigned k)
{
    Oid oid=RelationGetRelid(p->r);
    unsigned index=(oid*31U+MyDatabaseId*17U+k)%RXD_LANES;
    RxdLane *l=&rxd_shared()->lanes[index];
    SpinLockAcquire(&l->mutex);
    if(l->db!=MyDatabaseId || l->relation!=oid ||
       l->generation!=p->meta.generation || l->width!=classes[k]){
        l->incarnation++;
        l->db=MyDatabaseId;
        l->relation=oid;
        l->generation=p->meta.generation;
        l->width=classes[k];
        memset(l->events,0,sizeof(l->events));
        l->batch.n=0;
        l->batch.cursor=(RxdCursor){0};
        l->spare=0;
        l->filling=l->drain=false;
    }
    return l;
}

static void
rxd_count(Pool *p,unsigned k,RxdEvent event,uint64 n)
{
    RxdLane *l=rxd_lock(p,k);
    l->events[event]+=n;
    SpinLockRelease(&l->mutex);
}
