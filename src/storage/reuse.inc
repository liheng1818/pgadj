/* Queue objects only when their last current root is replaced. The
 * transaction owning the queue entry must pass the global MVCC horizon.
 * Aborting a claim restores the item, whose old bytes are already dead. */
#include "executor/spi.h"

void
queue_aux(Pool *p,int kind,unsigned width,BlockNumber block,unsigned cell)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID,INT8OID,INT4OID};
    Datum args[]={Int64GetDatum(p->meta.generation),Int32GetDatum(kind),Int32GetDatum(width),
                  Int64GetDatum(block),Int32GetDatum(cell)};
    if(!plan){
        SPIPlanPtr q=SPI_prepare("INSERT INTO pgadj.retired_aux(generation,kind,width,block,cell)"
                                 " VALUES($1,$2,$3,$4,$5)",5,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("auxiliary retirement plan");
        plan=q;
    }
    if(SPI_execute_plan(plan,args,NULL,false,0)!=SPI_OK_INSERT || SPI_processed!=1)
        GUARD_ERROR("auxiliary retirement");
}

/* Backend-local hints, never reservations. A physical TID can disappear or
 * be recycled by VACUUM. Only the row locked and deleted by the current
 * transaction supplies a block/cell, after checking its class and horizon.
 * There is nothing to undo or transfer if this backend exits or aborts. */
#define RXD_BATCH 64
#define RXD_PROBE 8
#define RXD_REVISIT 32
typedef struct RxdHints {
    Oid relation;
    int64 generation;
    uint64 retired;
    int64 block;
    int32 cell;
    unsigned n,batches;
    ItemPointerData tids[RXD_BATCH];
} RxdHints;

static void
rxd_refill(RxdHints *h,Datum *args)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID,XID8OID,INT8OID,INT4OID};
    /* Vary the stride so backends starting together on a large queue
     * will not all resume their next scan at the same index key. */
    unsigned limit=RXD_BATCH-(unsigned)MyProcPid % (RXD_BATCH/4+1);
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
    if(h->batches>=RXD_REVISIT) h->batches=0;
    for(;;){
        args[3]=UInt64GetDatum(h->batches?h->retired:0);
        args[4]=Int64GetDatum(h->batches?h->block:0);
        args[5]=Int32GetDatum(h->batches?h->cell:0);
        if(SPI_execute_plan(plan,args,NULL,true,limit)!=SPI_OK_SELECT || SPI_processed>limit)
            GUARD_ERROR("RXD refill");
        if(SPI_processed || !h->batches) break;
        SPI_freetuptable(SPI_tuptable);
        h->batches=0;
    }
    if(SPI_processed){
        unsigned n=SPI_processed;
        TupleDesc d=SPI_tuptable->tupdesc;
        HeapTuple last=SPI_tuptable->vals[n-1];
        bool nil;
        /* Spread concurrent consumers over different parts of a batch. */
        unsigned offset=(unsigned)MyProcPid % n;
        for(unsigned i=0;i<n;i++){
            Datum tid=SPI_getbinval(SPI_tuptable->vals[i],d,1,&nil);
            if(nil) GUARD_ERROR("missing RXD candidate");
            h->tids[(i+offset)%n]=*DatumGetItemPointer(tid);
        }
        h->retired=DatumGetUInt64(SPI_getbinval(last,d,2,&nil));
        h->block=DatumGetInt64(SPI_getbinval(last,d,3,&nil));
        h->cell=DatumGetInt32(SPI_getbinval(last,d,4,&nil));
        h->n=n;
        h->batches++;
    }
    SPI_freetuptable(SPI_tuptable);
}

/* A miss in a private cache says nothing about the rest of the queue.
 * Probe another bounded slice of retired_class and lock just the winning
 * row. LIMIT applies before the horizon check, so an old snapshot cannot
 * turn one request into a scan of an entire size class. No pool lock here. */
static bool
rxd_direct(Pool *p,unsigned k,const RxdHints *h)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID,XID8OID,INT8OID,INT4OID};
    Datum args[]={Int64GetDatum(p->meta.generation),Int32GetDatum(RXD_PAGE),
                  Int32GetDatum(classes[k]),UInt64GetDatum(h->retired),
                  Int64GetDatum(h->block),Int32GetDatum(h->cell)};
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "DELETE FROM pgadj.retired_aux r WHERE r.ctid=("
            "SELECT ctid FROM pgadj.retired_aux WHERE ctid=ANY(ARRAY("
            "SELECT ctid FROM pgadj.retired_aux "
            "WHERE generation=$1 AND kind=$2 AND width=$3 "
            "AND (retired,block,cell)>($4,$5,$6) "
            "ORDER BY retired,block,cell LIMIT 128)) "
            "AND generation=$1 AND kind=$2 AND width=$3 "
            "AND pgadj._past_horizon(retired) LIMIT 1 FOR UPDATE SKIP LOCKED) "
            "RETURNING r.block,r.cell",6,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("RXD direct plan");
        plan=q;
    }
    for(;;){
        if(SPI_execute_plan(plan,args,NULL,false,0)!=SPI_OK_DELETE_RETURNING || SPI_processed>1)
            GUARD_ERROR("RXD direct claim");
        if(SPI_processed){rxd_count(p,k,RX_DIRECT,1);return true;}
        SPI_freetuptable(SPI_tuptable);
        if(!DatumGetInt64(args[4])) return false;
        /* Wrap once for earlier rows skipped by other consumers. */
        args[3]=UInt64GetDatum(0);
        args[4]=Int64GetDatum(0);
        args[5]=Int32GetDatum(0);
    }
}

/* Diagnostic sampling is opt-in. A probe miss can mean contention, not
 * staleness. Recheck the matching class in a separate snapshot and report
 * only missing hints and rows still protected by the visibility horizon. */
static void
rxd_inspect(Pool *p,unsigned k,Datum *args,unsigned n)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID,TIDARRAYOID};
    bool nil;
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "SELECT count(*),count(*) FILTER (WHERE NOT pgadj._past_horizon(retired)) "
            "FROM pgadj.retired_aux WHERE generation=$1 AND kind=$2 AND width=$3 "
            "AND ctid=ANY($4)",4,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("RXD inspect plan");
        plan=q;
    }
    if(SPI_execute_plan(plan,args,NULL,true,1)!=SPI_OK_SELECT || SPI_processed!=1)
        GUARD_ERROR("RXD inspect");
    rxd_count(p,k,RX_INSPECTED,n);
    rxd_count(p,k,RX_STALE,n-DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,1,&nil)));
    rxd_count(p,k,RX_UNSAFE,DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,2,&nil)));
    SPI_freetuptable(SPI_tuptable);
}

/* One bounded TID probe claims at most one slot. Do not lock unused hints
 * or make the next writer wait for a busy candidate. */
static bool
claim_rxd(Pool *p,unsigned k)
{
    static RxdHints cache[XD_CLASSES];
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID,TIDARRAYOID};
    Datum args[6]={Int64GetDatum(p->meta.generation),Int32GetDatum(RXD_PAGE),
                   Int32GetDatum(classes[k])};
    RxdHints *h=&cache[k];
    if(h->relation!=RelationGetRelid(p->r) || h->generation!=p->meta.generation){
        *h=(RxdHints){.relation=RelationGetRelid(p->r),.generation=p->meta.generation};
    }
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "DELETE FROM pgadj.retired_aux r WHERE r.ctid=("
            "SELECT ctid FROM pgadj.retired_aux "
            "WHERE ctid=ANY($4) AND generation=$1 AND kind=$2 AND width=$3 "
            "AND pgadj._past_horizon(retired) LIMIT 1 FOR UPDATE SKIP LOCKED) "
            "RETURNING r.block,r.cell,r.ctid",4,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("RXD claim plan");
        plan=q;
    }
    /* A previous transaction may have left only stale hints. Bound retries
     * and fall back to free bitmap slots or extension when necessary. */
    for(int pass=0;pass<2;pass++){
        Datum tids[RXD_PROBE];
        ArrayType *probe;
        unsigned n;
        if(!h->n){rxd_count(p,k,RX_REFILL,1);rxd_refill(h,args);}
        if(!h->n) return false;
        n=Min(h->n,RXD_PROBE);
        for(unsigned i=0;i<n;i++) tids[i]=ItemPointerGetDatum(&h->tids[h->n-1-i]);
        probe=construct_array(tids,n,TIDOID,sizeof(ItemPointerData),false,TYPALIGN_SHORT);
        args[3]=PointerGetDatum(probe);
        if(SPI_execute_plan(plan,args,NULL,false,0)!=SPI_OK_DELETE_RETURNING || SPI_processed>1)
            GUARD_ERROR("RXD claim");
        if(SPI_processed){
            bool nil;
            Datum claimed=SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,3,&nil);
            pfree(probe);
            if(nil) GUARD_ERROR("missing RXD claim");
            rxd_count(p,k,RX_CACHED,1);
            for(unsigned i=h->n-n;i<h->n;i++){
                if(ItemPointerEquals(&h->tids[i],DatumGetItemPointer(claimed))){
                    h->tids[i]=h->tids[h->n-1];
                    h->n--;
                    return true;
                }
            }
            GUARD_ERROR("unexpected RXD claim");
        }
        SPI_freetuptable(SPI_tuptable);
        rxd_count(p,k,RX_MISS,1);
        if(pgadj_rxd_diagnostics) rxd_inspect(p,k,args,n);
        pfree(probe);
        h->n-=n;
    }
    h->n=0;
    return rxd_direct(p,k,h);
}

static BlockNumber
claimed_slot(Pool *p,unsigned *cell)
{
    int64 block;
    unsigned slot;
    bool nil;
    block=DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,1,&nil));
    if(!nil && p->meta.role==RXD && block>p->meta.count)
        p->meta.count=pgadj_pool_size(p->r,&p->meta);
    if(nil || block<1 || block>p->meta.count) GUARD_ERROR("bad auxiliary block");
    slot=DatumGetInt32(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,2,&nil));
    if(nil || (slot && !cell)) GUARD_ERROR("bad auxiliary position");
    if(cell) *cell=slot;
    SPI_freetuptable(SPI_tuptable);
    return block;
}

BlockNumber
take_aux(Pool *p,int kind,unsigned width,unsigned *cell)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID};
    Datum args[]={Int64GetDatum(p->meta.generation),Int32GetDatum(kind),Int32GetDatum(width)};
    if(!plan){
        SPIPlanPtr q=SPI_prepare(
            "WITH cand AS MATERIALIZED (SELECT block,cell,retired FROM pgadj.retired_aux "
            "WHERE generation=$1 AND kind=$2 AND width=$3 ORDER BY retired,block,cell "
            "LIMIT 1 FOR UPDATE SKIP LOCKED) DELETE FROM pgadj.retired_aux r USING cand c "
            "WHERE r.generation=$1 AND r.kind=$2 AND r.block=c.block AND r.cell=c.cell "
            "AND pgadj._past_horizon(c.retired) RETURNING r.block,r.cell",3,types);
        if(!q || SPI_keepplan(q)) GUARD_ERROR("auxiliary claim plan");
        plan=q;
    }
    if(SPI_execute_plan(plan,args,NULL,false,0)!=SPI_OK_DELETE_RETURNING || SPI_processed>1)
        GUARD_ERROR("auxiliary claim");
    if(!SPI_processed){
        SPI_freetuptable(SPI_tuptable);
        return 0;
    }
    return claimed_slot(p,cell);
}

/* A direct root is a leaf, handled by replace_leaf. A multi-page
 * directory is materialized afresh, so none of its pages is inherited. */
void
pool_unlink(Pool *p,GraphRef prev,GraphRef next,uint64 vid)
{
    Buffer b;
    GraphHeader *h;
    unsigned kind,width;
    if(!prev.block || prev.slot==DIRECT_SLOT ||
       (prev.block==next.block && prev.slot==next.slot && prev.gen==next.gen)) return;
    b=pool_get(p,prev.block,BUFFER_LOCK_SHARE);
    h=header(BufferGetPage(b));
    kind=h->kind;
    width=h->count;
    if(kind==DDIR_ROOT){
        BlockNumber *children=palloc_array(BlockNumber,width);
        if(h->nentries!=vid) GUARD_ERROR("bad directory retirement");
        for(unsigned i=0;i<width;i++)
            children[i]=g32((char *)BufferGetPage(b)+GRAPH_HEADER_BYTES+i*8+4);
        UnlockReleaseBuffer(b);
        for(unsigned i=0;i<width;i++) queue_aux(p,DDIR_LEAF,0,children[i],0);
        queue_aux(p,DDIR_ROOT,0,prev.block,0);
        return;
    }
    if((kind!=DDIR_PAGE && kind!=RXD_PAGE) || prev.slot>=h->owner ||
       !(h->nentries&BIT64(prev.slot)) || g64(CELL(BufferGetPage(b),width,prev.slot))!=vid ||
       g16(CELL(BufferGetPage(b),width,prev.slot)+8)!=prev.gen) GUARD_ERROR("invalid superseded slot");
    UnlockReleaseBuffer(b);
    if(prev.gen<PG_UINT16_MAX){
        queue_aux(p,kind,width,prev.block,prev.slot);
        if(kind==RXD_PAGE){
            unsigned k;
            for(k=0;k<XD_CLASSES && classes[k]!=width;k++);
            if(k==XD_CLASSES) GUARD_ERROR("unknown retired class");
            rxd_count(p,k,RX_RETIRED,1);
        }
    }
}

/* Never clear a live bitmap. Replace exactly one unlinked slot, keeping
 * the generation monotonic even after an aborted write. */
static bool
reuse_cell(Pool *p,unsigned k,const char *bytes,unsigned used,GraphRef *ref)
{
    unsigned width=classes[k];
    int kind=p->meta.role==RXD ? RXD_PAGE : DDIR_PAGE;
    BlockNumber blk;
    unsigned i=0;
    for(;;){
        Buffer b;
        Page page;
        GraphHeader *h;
        GenericXLogState *wal;
        char *dest;
        uint16 gen;
        if(kind==RXD_PAGE){
            if(!claim_rxd(p,k)) return false;
            blk=claimed_slot(p,&i);
        }else if(!(blk=take_aux(p,kind,width,&i))) return false;
        b=pool_get(p,blk,BUFFER_LOCK_EXCLUSIVE);
        page=BufferGetPage(b);
        h=header(page);
        if(h->kind!=kind || h->count!=width || i>=h->owner || !(h->nentries&BIT64(i)))
            GUARD_ERROR("bad retired slot");
        gen=g16(CELL(page,width,i)+8);
        if(gen==PG_UINT16_MAX){
            UnlockReleaseBuffer(b);
            if(kind==RXD_PAGE) rxd_count(p,k,RX_EXHAUSTED,1);
            continue;
        }
        wal=GenericXLogStart(p->r);
        page=GenericXLogRegisterBuffer(wal,b,0);
        dest=CELL(page,width,i);
        memcpy(dest,bytes,used);
        memset(dest+used,0,width-used);
        s16(dest+8,gen+1);
        *ref=(GraphRef){blk,i,gen+1};
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(b);
        if(kind==RXD_PAGE) rxd_count(p,k,RX_REUSED,1);
        return true;
    }
}
