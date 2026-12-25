#include "catalog/pg_am_d.h"
#include "access/htup_details.h"
/* One backend-local copy of decoded declarations. Never cache graph data,
 * a gate, a snapshot, a reader or an executable plan. The registry and
 * physical binding are checked separately on every execution. */
typedef struct GMappings {
    MemoryContext ctx;
    uint64 epoch;
    Oid role,heap,edges;
    int64 generation;
    int pins,nfields,nlabels,ntypes;
    StringInfoData image;
    GLabel labels[GX_SLOTS];
    GField fields[GX_SLOTS];
    GType types[GX_SLOTS];
} GMappings;
static GMappings *gm_last;

static void gm_unpin(void *p){((GMappings *)p)->pins--;}
static void
gm_pin(GMappings *m)
{
    MemoryContextCallback *pin=palloc(sizeof(*pin));
    pin->func=gm_unpin;
    pin->arg=m;
    MemoryContextRegisterResetCallback(CurrentMemoryContext,pin);
    m->pins++;
}

/* Compare complete, length-delimited metadata, never a hash, TID, row
 * count or transaction ID. A toasted pointer is not a value. Decline
 * caching when an external datum or oversized declaration is present.
 * The bytes start at the tuple shape, excluding MVCC and the tuple TID.
 * A changed hint bit may cause a harmless cache miss. */
static bool
gm_image(Datum graph,StringInfo image)
{
    const char *tables[]={"vertex_model","edge_model"};
    for(int i=0;i<lengthof(tables);i++){
        Relation r=catalog_open(tables[i]);
        Oid oid=RelationGetRelid(r);
        ScanKeyData sk;
        TableScanDesc scan;
        TupleTableSlot *slot;
        bool ok=true;
        if(r->rd_rel->relam!=HEAP_TABLE_AM_OID){
            table_close(r,NoLock);
            return false;
        }
        appendBinaryStringInfo(image,(char *)&oid,sizeof(oid));
        slot=table_slot_create(r,NULL);
        text_key(&sk,r,"graph_name",graph);
        scan=table_beginscan(r,GetActiveSnapshot(),1,&sk);
        while(table_scan_getnextslot(scan,ForwardScanDirection,slot)){
            bool release;
            HeapTuple t=ExecFetchSlotHeapTuple(slot,false,&release);
            int start=offsetof(HeapTupleHeaderData,t_infomask2);
            int len=t->t_len-start;
            if(HeapTupleHasExternal(t) || len<=0 || len>65536-image->len) ok=false;
            else{
                appendBinaryStringInfo(image,(char *)&len,sizeof(len));
                appendBinaryStringInfo(image,(char *)t->t_data+start,len);
            }
            if(release) heap_freetuple(t);
            if(!ok) break;
        }
        ExecDropSingleTupleTableSlot(slot);
        table_endscan(scan);
        table_close(r,NoLock);
        if(!ok) return false;
        {
            int end=0;
            appendBinaryStringInfo(image,(char *)&end,sizeof(end));
        }
    }
    return true;
}

static bool
gm_reuse(GQuery *q,StringInfo image)
{
    GMappings *m=gm_last;
    if(!m || m->role!=GetUserId() || m->epoch!=gp_epoch ||
       m->heap!=q->graph.heap || m->edges!=q->graph.edges ||
       m->generation!=q->graph.generation || m->image.len!=image->len ||
       memcmp(m->image.data,image->data,image->len)) return false;
    gm_pin(m);
    q->nlabels=m->nlabels;q->nfields=m->nfields;q->ntypes=m->ntypes;
    memcpy(q->labels,m->labels,m->nlabels*sizeof(GLabel));
    memcpy(q->fields,m->fields,m->nfields*sizeof(GField));
    memcpy(q->types,m->types,m->ntypes*sizeof(GType));
    q->info->model_hits++;
    return true;
}

/* Publish only after full validation. All strings, label IDs and column
 * sets belong to ctx. A suspended scan pins its own decoded declarations. */
static void
gm_publish(GQuery *q,MemoryContext ctx,StringInfo image,uint64 epoch)
{
    GMappings *m;
    if(epoch!=gp_epoch || (gm_last && gm_last->pins) ||
       MemoryContextMemAllocated(ctx,true)>512*1024) return;
    m=MemoryContextAllocZero(ctx,sizeof(*m));
    m->ctx=ctx;m->epoch=epoch;m->role=GetUserId();
    m->heap=q->graph.heap;m->edges=q->graph.edges;m->generation=q->graph.generation;
    m->image=*image;
    m->nlabels=q->nlabels;m->nfields=q->nfields;m->ntypes=q->ntypes;
    memcpy(m->labels,q->labels,m->nlabels*sizeof(GLabel));
    memcpy(m->fields,q->fields,m->nfields*sizeof(GField));
    memcpy(m->types,q->types,m->ntypes*sizeof(GType));
    gm_pin(m);
    MemoryContextSetParent(ctx,CacheMemoryContext);
    if(gm_last) MemoryContextDelete(gm_last->ctx);
    gm_last=m;
}
