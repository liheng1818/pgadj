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

BlockNumber
take_aux(Pool *p,int kind,unsigned width,unsigned *cell)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT4OID,INT4OID};
    Datum args[]={Int64GetDatum(p->meta.generation),Int32GetDatum(kind),Int32GetDatum(width)};
    int64 block;
    unsigned slot;
    bool nil;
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
    if(!SPI_processed) return 0;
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
    if(prev.gen<PG_UINT16_MAX) queue_aux(p,kind,width,prev.block,prev.slot);
}

/* Never clear a live bitmap. Replace exactly one unlinked slot, keeping
 * the generation monotonic even after an aborted write. */
static bool
reuse_cell(Pool *p,unsigned width,const char *bytes,unsigned used,GraphRef *ref)
{
    int kind=p->meta.role==RXD ? RXD_PAGE : DDIR_PAGE;
    BlockNumber blk;
    unsigned i=0;
    while((blk=take_aux(p,kind,width,&i))){
        Buffer b=pool_get(p,blk,BUFFER_LOCK_EXCLUSIVE);
        Page page=BufferGetPage(b);
        GraphHeader *h=header(page);
        GenericXLogState *wal;
        char *dest;
        uint16 gen;
        if(h->kind!=kind || h->count!=width || i>=h->owner || !(h->nentries&BIT64(i)))
            GUARD_ERROR("bad retired slot");
        gen=g16(CELL(page,width,i)+8);
        if(gen==PG_UINT16_MAX){UnlockReleaseBuffer(b);continue;}
        wal=GenericXLogStart(p->r);
        page=GenericXLogRegisterBuffer(wal,b,0);
        dest=CELL(page,width,i);
        memcpy(dest,bytes,used);
        memset(dest+used,0,width-used);
        s16(dest+8,gen+1);
        *ref=(GraphRef){blk,i,gen+1};
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(b);
        return true;
    }
    return false;
}
