/* A monotone bit in the spare NODE tail means that a version may exist.
 * It is a hint only. Failed transactions can leave a bit set. Membership,
 * root, inline values, and the two immutable route refs come from the SAME
 * snapshot as the visible heap row. Unmarked VIDs keep direct addressing.
 * Hash probes recheck both keys, including hash collisions and other graphs. */
#include "executor/spi.h"
#include "access/genam.h"
#include "catalog/namespace.h"
#include "utils/fmgroids.h"
#include "utils/array.h"
#include "utils/hsearch.h"
#include "access/xact.h"
#define CHANGED_POS (NULL_POS-BITMAP_BYTES)
StaticAssertDecl(GRAPH_HEADER_BYTES+100*80<=CHANGED_POS && GRAPH_HEADER_BYTES+77*104<=CHANGED_POS,"NODE history hint");
#define OBIT(a) (1U<<((a).slot%8))
#define OCTET(p,pos,a) (((uint8 *)(p))[(pos)+(a).slot/8])
static void
apply_image(Page p,Address a,const char *data,int len)
{
    unsigned width=layouts[header(p)->flags].node_width;
    if(len!=(int)width+1 || ((unsigned char)data[0])>2) GUARD_ERROR("malformed slot image");
    memcpy(p+a.off,data+1,width);
    if(data[0]) OCTET(p,MAP_POS,a)|=OBIT(a);
    else OCTET(p,MAP_POS,a)&=~OBIT(a);
    if(data[0]==2) OCTET(p,NULL_POS,a)|=OBIT(a);
    else OCTET(p,NULL_POS,a)&=~OBIT(a);
}

static void
k_version(Page p,Address a,int64 id)
{
    Oid ns=get_namespace_oid("pgadj",false);
    Relation tab=table_open(get_relname_relid("slot_history",ns),AccessShareLock);
    Relation idx=index_open(get_relname_relid("slot_by_vid",ns),AccessShareLock);
    TupleTableSlot *slot=table_slot_create(tab,NULL);
    IndexScanDesc scan=index_beginscan(tab,idx,GetActiveSnapshot(),NULL,1,0);
    ScanKeyData key;
    bool found=false;
    ScanKeyInit(&key,1,HTEqualStrategyNumber,F_INT8EQ,Int64GetDatum(id));
    index_rescan(scan,&key,1,NULL,0);
    while(index_getnext_slot(scan,ForwardScanDirection,slot)){
        bool n;
        bytea *img;
        if(DatumGetInt64(slot_getattr(slot,1,&n))!=(int64)header(p)->generation ||
           DatumGetInt64(slot_getattr(slot,2,&n))!=id) continue;
        if(found) GUARD_ERROR("duplicate visible graph version");
        found=true;
        img=DatumGetByteaPP(slot_getattr(slot,3,&n));
        apply_image(p,a,VARDATA_ANY(img),VARSIZE_ANY_EXHDR(img));
    }
    index_endscan(scan);
    ExecDropSingleTupleTableSlot(slot);
    index_close(idx,AccessShareLock);
    table_close(tab,AccessShareLock);
}
/* Caller holds a pin and shared content lock. Never acquire catalog or
 * heap locks with the NODE content lock held. Original bytes are immutable. */
static inline Page
k_view(Buffer b,Address a,int64 id,PGAlignedBlock *scratch)
{
    Page p=BufferGetPage(b);
    if(!(OCTET(p,CHANGED_POS,a)&OBIT(a))) return p;
    memcpy(scratch->data,p,BLCKSZ);
    LockBuffer(b,BUFFER_LOCK_UNLOCK);
    k_version(scratch->data,a,id);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    return scratch->data;
}
