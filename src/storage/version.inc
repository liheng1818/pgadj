/* The monotone bit refers ONLY to changes in membership/routing.
 * Property changes do not create images in this auxiliary table. */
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
    char *r=p+a.off;
    bool was_xd=get_ref(r+16).block!=0;
    if(len==2 && !g16(data)){
        memset(r,0,width);
        OCTET(p,MAP_POS,a)&=~OBIT(a);
        return;
    }
    if((len!=18 && len!=(int)width-14) || !g16(data))
        GUARD_ERROR("malformed topology image");
    /* Keep the independently published candidate and coverage. Never
     * interpret an old inline adjacency as a new text property tail. */
    s16(r+6,g16(data));
    memcpy(r+16,data+2,16);
    if(len==18){
        if(!was_xd || !get_ref(r+16).block) memset(r+32,0,width-32);
    }else{
        if(get_ref(r+16).block) GUARD_ERROR("unexpected topology payload");
        memcpy(r+32,data+18,width-32);
    }
    OCTET(p,MAP_POS,a)|=OBIT(a);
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
 * heap locks with the NODE content lock held. All slot bytes are copied under the lock. */
static inline Page
k_view(Buffer b,Address a,int64 id,PGAlignedBlock *scratch)
{
    Page p=BufferGetPage(b);
    if(!(OCTET(p,CHANGED_POS,a)&OBIT(a))){
        if((OCTET(p,MAP_POS,a)&OBIT(a)) || !g16(p+a.off+4)) return p;
        /* A reserved VID may have an unpublished candidate after an
         * INSERT abort or between candidate and membership publication. */
        if(!(g16(p+a.off+4)&PGADJ_DIRTY)) return p;
        memcpy(scratch->data,p,BLCKSZ);
        memset(scratch->data+a.off,0,layouts[header(p)->flags].node_width);
        return scratch->data;
    }
    memcpy(scratch->data,p,BLCKSZ);
    LockBuffer(b,BUFFER_LOCK_UNLOCK);
    k_version(scratch->data,a,id);
    if(!(OCTET(scratch->data,MAP_POS,a)&OBIT(a)))
        memset(scratch->data+a.off,0,layouts[header(scratch->data)->flags].node_width);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    return scratch->data;
}
