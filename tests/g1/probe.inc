/* G1 measurement-only code appended to a private build of F3 scan.c.
 * No new on-disk fields, no persisted properties outside the two heaps.
 * Each property is loaded in the slot already checked under this snapshot. */
#include "executor/instrument.h"
#include "mb/pg_wchar.h"
#include <time.h>
typedef struct G1Probe {
    struct IndexFetchTableData *scan;
    TupleTableSlot *slot;
    AttrNumber vid,label,stamp,name,edge_stamp;
    bool project_v,project_name,project_e,fetch_v,fetch_e;
    uint64 vsum,esum;
} G1Probe;

static uint64
clock_ns(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64)t.tv_sec*1000000000+t.tv_nsec;
}
static AttrNumber
g1_attr(Relation heap,const char *key,Oid expected)
{
    AttrNumber a=get_attnum(RelationGetRelid(heap),key);
    if(a<=0 || TupleDescAttr(RelationGetDescr(heap),a-1)->atttypid!=expected)
        GUARD_ERROR("missing or invalid G1 property");
    return a;
}
static Datum
g1_get(TupleTableSlot *slot,AttrNumber a)
{
    bool null;
    Datum d=slot_getattr(slot,a,&null);
    if(null) GUARD_ERROR("unexpected NULL on a G1 Person/KNOWS");
    return d;
}
void
g1_vertex(HeapGate *gate,ItemPointerData tid,uint64 vid,uint16 label)
{
    G1Probe *p=gate->g1;
    bool again=false,dead=false;
    if(ItemPointerGetBlockNumber(&tid)>=gate->blocks) GUARD_ERROR("G1 vertex root outside heap");
    table_index_fetch_reset(p->scan);
    if(!table_index_fetch_tuple(p->scan,&tid,GetActiveSnapshot(),p->slot,&again,&dead)||again||dead)
        GUARD_ERROR("G1 vertex root not uniquely visible");
    if(DatumGetInt64(g1_get(p->slot,p->vid))!=vid || DatumGetInt32(g1_get(p->slot,p->label))!=label)
        GUARD_ERROR("G1 vertex root key mismatch");
    if(p->project_name){
        Datum d=g1_get(p->slot,p->name);
        text *s=DatumGetTextPP(d);
        p->vsum+=pg_mbstrlen_with_len(VARDATA_ANY(s),VARSIZE_ANY_EXHDR(s));
        if((Pointer)s!=DatumGetPointer(d)) pfree(s);
    }else if(p->project_v){
        p->vsum+=DatumGetInt64(g1_get(p->slot,p->stamp));
    }
    gate->fetches++;
    ExecClearTuple(p->slot);
}
