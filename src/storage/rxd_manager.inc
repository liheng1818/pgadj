/* retired_aux is the durable queue. Batch retirements within one graph
 * mutation, never across SQL writes or (sub)transaction boundaries.
 * Store values, not pointers into the per-owner memory context. */
#include "access/table.h"
#include "utils/snapmgr.h"
#include "utils/xid8.h"

void
rxd_flush_retired(Pool *p)
{
    static SPIPlanPtr plan;
    RxdRetireBatch *b=p->retire;
    Oid types[]={INT8OID,INT4OID,INT4ARRAYOID,INT8ARRAYOID,INT4ARRAYOID};
    Datum args[5],widths[RXD_RETIRE_MAX],blocks[RXD_RETIRE_MAX],cells[RXD_RETIRE_MAX];
    if(!b || !b->n) return;
    if(b->n==1){
        queue_aux(p,RXD_PAGE,b->widths[0],b->blocks[0],b->cells[0]);
        b->n=0;
        return;
    }
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "INSERT INTO pgadj.retired_aux(generation,kind,width,block,cell) "
            "SELECT $1,$2,w,blk,c FROM ROWS FROM (pg_catalog.unnest($3),"
            "pg_catalog.unnest($4),pg_catalog.unnest($5)) AS rows_(w,blk,c)",5,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("RXD retirement plan");
        plan=q;
    }
    for(unsigned i=0;i<b->n;i++){
        widths[i]=Int32GetDatum(b->widths[i]);
        blocks[i]=Int64GetDatum(b->blocks[i]);
        cells[i]=Int32GetDatum(b->cells[i]);
    }
    args[0]=Int64GetDatum(p->meta.generation);
    args[1]=Int32GetDatum(RXD_PAGE);
    args[2]=PointerGetDatum(construct_array(widths,b->n,INT4OID,4,true,TYPALIGN_INT));
    args[3]=PointerGetDatum(construct_array(blocks,b->n,INT8OID,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE));
    args[4]=PointerGetDatum(construct_array(cells,b->n,INT4OID,4,true,TYPALIGN_INT));
    if(SPI_execute_plan(plan,args,NULL,false,0)!=SPI_OK_INSERT || SPI_processed!=b->n)
        GUARD_ERROR("RXD batch retirement");
    for(int i=2;i<5;i++) pfree(DatumGetPointer(args[i]));
    b->n=0;
}

static void
rxd_retire(Pool *p,unsigned width,GraphRef prev)
{
    RxdRetireBatch *b=p->retire;
    if(!b){
        queue_aux(p,RXD_PAGE,width,prev.block,prev.slot);
        return;
    }
    b->widths[b->n]=width;
    b->blocks[b->n]=prev.block;
    b->cells[b->n++]=prev.slot;
    if(b->n==RXD_RETIRE_MAX) rxd_flush_retired(p);
}

/* Retired XIDs are sorted. Stop at the first protected XID, without
 * advancing the cursor past it. The DELETE must still check the actual
 * tuple: VACUUM may recycle a TID after the refill snapshot goes away. */
static unsigned
rxd_eligible(Pool *p,unsigned k)
{
    Relation rel=table_open(get_relname_relid("slot_history",get_namespace_oid("pgadj",false)),AccessShareLock);
    GlobalVisState *vis=GlobalVisTestFor(rel);
    unsigned n=0;
    while(n<SPI_processed){
        bool nil;
        Datum xid=SPI_getbinval(SPI_tuptable->vals[n],SPI_tuptable->tupdesc,2,&nil);
        if(nil) GUARD_ERROR("missing RXD retirement xid");
        if(!GlobalVisTestIsRemovableFullXid(vis,DatumGetFullTransactionId(xid))) break;
        n++;
    }
    table_close(rel,AccessShareLock);
    if(pgadj_rxd_diagnostics){
        rxd_count(p,k,RX_INSPECTED,n+(n<SPI_processed));
        if(n<SPI_processed) rxd_count(p,k,RX_UNSAFE,1);
    }
    return n;
}

/* The shared queue distributes each hint once per refill. The transactional
 * DELETE below remains authoritative even across VACUUM or backend exit. */
static void
rxd_refill(Pool *p,unsigned k,RxdBatch *h,Datum *args,bool prefetch)
{
    static SPIPlanPtr plan;
    unsigned n;
    Oid types[]={INT8OID,INT4OID,INT4OID,XID8OID,INT8OID,INT4OID};
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "SELECT ctid,retired,block,cell FROM pgadj.retired_aux "
            "WHERE generation=$1 AND kind=$2 AND width=$3 "
            "AND (retired,block,cell)>($4,$5,$6) "
            "ORDER BY retired,block,cell LIMIT " CppAsString2(RXD_BATCH),6,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("RXD refill plan");
        plan=q;
    }
    /* Seek past the previous batch using retired_class. Periodically wrap
     * even under sustained growth so skipped rows cannot starve forever. */
    if(h->cursor.batches>=RXD_REVISIT){
        if(prefetch) return;
        h->cursor.batches=0;
    }
    for(;;){
        args[3]=UInt64GetDatum(h->cursor.batches?h->cursor.retired:0);
        args[4]=Int64GetDatum(h->cursor.batches?h->cursor.block:0);
        args[5]=Int32GetDatum(h->cursor.batches?h->cursor.cell:0);
        if(SPI_execute_plan(plan,args,NULL,true,0)!=SPI_OK_SELECT || SPI_processed>RXD_BATCH)
            GUARD_ERROR("RXD refill");
        n=SPI_processed ? rxd_eligible(p,k) : 0;
        if(n || prefetch || !h->cursor.batches) break;
        SPI_freetuptable(SPI_tuptable);
        h->cursor.batches=0;
    }
    if(n){
        TupleDesc d=SPI_tuptable->tupdesc;
        HeapTuple last=SPI_tuptable->vals[n-1];
        bool nil;
        for(unsigned i=0;i<n;i++){
            Datum tid=SPI_getbinval(SPI_tuptable->vals[i],d,1,&nil);
            if(nil) GUARD_ERROR("missing RXD candidate");
            h->tids[n-1-i]=*DatumGetItemPointer(tid);
        }
        h->cursor.retired=DatumGetUInt64(SPI_getbinval(last,d,2,&nil));
        h->cursor.block=DatumGetInt64(SPI_getbinval(last,d,3,&nil));
        h->cursor.cell=DatumGetInt32(SPI_getbinval(last,d,4,&nil));
        h->n=n;
        h->cursor.batches++;
    }
    SPI_freetuptable(SPI_tuptable);
}

typedef enum RxdOffer { RX_READY, RX_BUSY, RX_DRY } RxdOffer;

/* Refill cooperatively before the queue runs dry. Keep consuming older
 * hints during SPI, never wrap while they remain in the ready queue.
 * Only a successful transactional DELETE reserves space. Aborts put the
 * row back in retired_aux, and a periodic rewind rediscovers it. */
static RxdOffer
rxd_pop(Pool *p,unsigned k,Datum *args,ItemPointerData *tid,RxdCursor *cursor)
{
    RxdLane *l=rxd_lock(p,k);
    RxdBatch batch;
    uint64 incarnation;
    bool got=l->batch.n>0;
    *cursor=l->batch.cursor;
    if(got) *tid=l->batch.tids[--l->batch.n];
    /* FATAL backend exit can bypass PG_CATCH. Bound the number of
     * empty-queue bypasses and fence off a delayed refill owner's result. */
    if(!got && l->filling && ++l->bypass>=2*RXD_BATCH){
        l->incarnation++;
        l->filling=false;
    }
    if(l->filling || (got && (l->drain || l->batch.n>RXD_LOW_WATER))){
        SpinLockRelease(&l->mutex);
        return got ? RX_READY : RX_BUSY;
    }
    l->filling=true;
    l->bypass=0;
    incarnation=l->incarnation;
    l->events[RX_REFILL]++;
    SpinLockRelease(&l->mutex);

    batch.cursor=*cursor;
    batch.n=0;
    PG_TRY();
    {
        rxd_refill(p,k,&batch,args,got);
    }
    PG_CATCH();
    {
        SpinLockAcquire(&l->mutex);
        if(l->incarnation==incarnation) l->filling=false;
        SpinLockRelease(&l->mutex);
        PG_RE_THROW();
    }
    PG_END_TRY();
    *cursor=batch.cursor;
    if(!got && batch.n){
        *tid=batch.tids[--batch.n];
        got=true;
    }
    SpinLockAcquire(&l->mutex);
    if(l->incarnation==incarnation){
        RxdBatch *queue=&l->batch;
        queue->cursor=batch.cursor;
        if(batch.n){
            memmove(queue->tids+batch.n,queue->tids,queue->n*sizeof(ItemPointerData));
            memcpy(queue->tids,batch.tids,batch.n*sizeof(ItemPointerData));
            queue->n+=batch.n;
        }
        l->drain=!batch.n;
        l->filling=false;
    }
    SpinLockRelease(&l->mutex);
    return got ? RX_READY : RX_DRY;
}

/* One optional bitmap hint per class. Never trust a hint as a reservation
 * or skip the ordinary scan if another writer already used the last bit. */
static BlockNumber
rxd_spare(Pool *p,unsigned k)
{
    RxdLane *l=rxd_lock(p,k);
    BlockNumber blk=l->spare;
    SpinLockRelease(&l->mutex);
    return blk;
}

static void
rxd_note_page(Pool *p,unsigned k,BlockNumber blk,bool allocated,RxdEvent event)
{
    RxdLane *l=rxd_lock(p,k);
    if(allocated){
        l->events[event]++;
        l->spare=blk;
    }else if(l->spare==blk) l->spare=0;
    SpinLockRelease(&l->mutex);
}
