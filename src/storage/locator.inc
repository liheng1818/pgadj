/* L: the binding index already belongs to the vertex heap. Its data pages
 * keep only prior roots and a VID (for recheck and VACUUM). No XIDs, property
 * values, route copies or user-defined visibility rules. A WAL-logged append
 * precedes publication of the tagged candidate in NODE. An aborted publication
 * is safe: table AM tests each candidate against the caller's snapshot.
 * A new numbering cycle starts only after all links are detached and
 * the last in-flight history walker has released its interlock. */
#include "access/visibilitymap.h"
#include "utils/snapmgr.h"
typedef struct LocatorMeta {
    uint64 entries;
    uint64 swept;
    Oid peer;
    uint32 magic;
    BlockNumber allocated;
    uint32 cycles;
} LocatorMeta;
typedef struct Locator {
    uint64 vid, prev;
    ItemPointerData tid;
    uint16 pad;
} Locator;
#define LOC_MAGIC 0x4c303831U
#define LOC_CAP ((BLCKSZ-GRAPH_HEADER_BYTES)/sizeof(Locator))
#define LOC_META(p) ((Locator *)((char *)(p)+GRAPH_HEADER_BYTES))
#define LOC_INFO(p) ((LocatorMeta *)((char *)(p)+GRAPH_HEADER_BYTES+sizeof(GraphLayout)))
StaticAssertDecl(sizeof(Locator)==24,"TID log entry");
static void
link_peer(Relation r,Oid peer)
{
    Buffer buf=ReadBuffer(r,0);
    GenericXLogState *wal=GenericXLogStart(r);
    Page p;
    LockBuffer(buf,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,buf,0);
    *LOC_INFO(p)=(LocatorMeta){.peer=peer,.magic=LOC_MAGIC};
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(buf);
}
void
pgadj_link_vertex(Relation vi,Oid nodeid)
{
    Relation node=open_part(nodeid,NODE,RowExclusiveLock);
    link_peer(vi,nodeid);
    link_peer(node,RelationGetRelid(vi));
    relation_close(node,NoLock);
}
static LocatorMeta
locator_meta(Relation r)
{
    Buffer b=ReadBuffer(r,0);
    LocatorMeta m;
    LockBuffer(b,BUFFER_LOCK_SHARE);
    m=*LOC_INFO(BufferGetPage(b));
    UnlockReleaseBuffer(b);
    if(m.magic!=LOC_MAGIC || !OidIsValid(m.peer) || m.swept>m.entries ||
       m.entries>(uint64)MaxBlockNumber*LOC_CAP) GUARD_ERROR("invalid vertex binding descriptor");
    return m;
}
bool
pgadj_tid_log_valid(Relation vi,const GraphHeader *h)
{
    Buffer b=ReadBuffer(vi,0);
    Page p;
    uint64 pages,physical;
    bool ok;
    LockBuffer(b,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);
    pages=(LOC_INFO(p)->entries+LOC_CAP-1)/LOC_CAP;
    physical=RelationGetNumberOfBlocks(vi)-1;
    ok=LOC_INFO(p)->magic==LOC_MAGIC && LOC_INFO(p)->swept<=LOC_INFO(p)->entries &&
       header(p)->generation==h->generation && pages<=MaxBlockNumber &&
       pages<=LOC_INFO(p)->allocated && physical>=LOC_INFO(p)->allocated &&
       physical<=(uint64)LOC_INFO(p)->allocated+1;
    if(ok && physical>LOC_INFO(p)->allocated){
        Buffer tail=ReadBuffer(vi,physical);
        LockBuffer(tail,BUFFER_LOCK_SHARE);
        ok=PageIsNew(BufferGetPage(tail));
        UnlockReleaseBuffer(tail);
    }
    UnlockReleaseBuffer(b);
    return ok;
}
static void
check_locator(Page page,Relation vi,BlockNumber blk,uint64 gen)
{
    GraphHeader *h=header(page);
    if(PageIsNew(page) || PageGetPageSize(page)!=BLCKSZ || h->magic!=GRAPH_MAGIC ||
       h->kind!=TID_LOG_PAGE || h->role!=VERTEX_BIND || h->generation!=gen ||
       h->block!=blk || h->count>LOC_CAP || h->self!=RelationGetRelid(vi) ||
       h->fileno!=vi->rd_locator.relNumber) GUARD_ERROR("wrong TID history page");
}
static uint64
append_locators(Relation vi,uint64 gen,const Locator *entries,unsigned n,unsigned *taken)
{
    Buffer m=ReadBuffer(vi,0),b;
    BlockNumber blk;
    uint64 pos;
    unsigned off;
    GenericXLogState *wal=GenericXLogStart(vi);
    Page meta,p;
    LockBuffer(m,BUFFER_LOCK_EXCLUSIVE);
    meta=GenericXLogRegisterBuffer(wal,m,0);
    pos=LOC_INFO(meta)->entries;
    if(LOC_INFO(meta)->magic!=LOC_MAGIC || header(meta)->generation!=gen ||
       pos>=(uint64)MaxBlockNumber*LOC_CAP)
        GUARD_ERROR("bad TID history sequence");
    blk=1+pos/LOC_CAP;off=pos%LOC_CAP;
    *taken=Min(n,LOC_CAP-off);
    for(unsigned j=0;j<*taken;j++)
        if(entries[j].prev>pos) GUARD_ERROR("invalid previous locator");
    b=ReadBuffer(vi,!off && RelationGetNumberOfBlocks(vi)==blk ? P_NEW : blk);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    if(BufferGetBlockNumber(b)!=blk) GUARD_ERROR("unexpected TID history page");
    p=GenericXLogRegisterBuffer(wal,b,off?0:GENERIC_XLOG_FULL_IMAGE);
    if(!off){
        if(blk<=LOC_INFO(meta)->allocated)
            check_locator(BufferGetPage(b),vi,blk,gen);
        else{
            if(!PageIsNew(BufferGetPage(b)) || blk!=LOC_INFO(meta)->allocated+1)
                GUARD_ERROR("nonempty TID history tail");
            LOC_INFO(meta)->allocated=blk;
        }
        PageInit(p,BLCKSZ,0);
        ((PageHeader)p)->pd_lower=BLCKSZ;
        *header(p)=*header(meta);
        header(p)->kind=TID_LOG_PAGE;header(p)->count=0;header(p)->block=blk;
    }else check_locator(p,vi,blk,gen);
    if(header(p)->count!=off) GUARD_ERROR("TID history gap");
    memcpy(LOC_META(p)+off,entries,*taken*sizeof(Locator));
    header(p)->count+=*taken;
    LOC_INFO(meta)->entries=pos+*taken;
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    UnlockReleaseBuffer(m);
    return pos+1;
}
static Locator
old_locator(Relation vi,uint64 gen,uint64 pos)
{
    BlockNumber blk;
    unsigned off;
    Buffer b;
    Page p;
    Locator e;
    if(!pos || pos>(uint64)MaxBlockNumber*LOC_CAP) GUARD_ERROR("TID history address out of range");
    blk=1+(pos-1)/LOC_CAP;off=(pos-1)%LOC_CAP;
    b=ReadBuffer(vi,blk);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);
    check_locator(p,vi,blk,gen);
    if(header(p)->count<=off) GUARD_ERROR("unpublished TID history entry");
    e=LOC_META(p)[off];
    UnlockReleaseBuffer(b);
    if(e.prev>=pos || e.pad) GUARD_ERROR("invalid TID history link");
    return e;
}
static ItemPointerData
untag(ItemPointerData t)
{
    t.ip_posid&=ROOT_OFFSET;
    return t;
}

/* MaxBlockNumber * 336 fits in 41 bits. The high 23 bits are available
 * for a signed scalar while its usual word holds a link. Keep the null
 * bitmap unchanged. Larger values fall back to Heap until refresh. */
#define LINK_BITS 41
#define LINK_MASK ((UINT64CONST(1)<<LINK_BITS)-1)
StaticAssertDecl((uint64)MaxBlockNumber*LOC_CAP<=LINK_MASK,"locator does not fit");
static inline uint64
history_link(const char *word)
{
    return g64(word)&LINK_MASK;
}
static inline int64
packed_scalar(const char *word)
{
    uint64 u=g64(word)>>LINK_BITS;
    return (int64)(u^0x400000U)-0x400000;
}

/* Graph writers serialize. VACUUM cannot refresh in the presence of a
 * heap writer. Avoid holding a NODE content lock while touching the log. */
typedef struct CoverChange {
    uint64 vid;
    ItemPointerData tid;
    uint16 keep;
    uint64 packed;
    unsigned off;
} CoverChange;

static Locator
previous_cover(const char *r,CoverChange *c)
{
    Locator old={.vid=c->vid};
    uint16 keep=c->keep;
    uint64 packed=0;
    memcpy(&old.tid,r,6);
    /* No publication, including a rolled-back change, can bring a
     * certificate back. Only a safe VACUUM or rebuild resets this chain. */
    if(invalidated(old.tid)) keep&=old.tid.ip_posid;
    if(!get_ref(r+16).block || !g16(r+X1_BYTES)) keep&=~KEEP_TAIL;
    if(keep&KEEP_SCALAR){
        int64 v=invalidated(old.tid)?packed_scalar(r+8):(int64)g64(r+8);
        if(v < -4194304 || v > 4194303) keep&=~KEEP_SCALAR;
        else packed=((uint64)v)<<LINK_BITS;
    }
    if(invalidated(old.tid)){
        old.prev=history_link(r+8);
        old.tid=untag(old.tid);
    }
    c->keep=keep;
    c->packed=packed;
    return old;
}

/* Cover and history never share a buffer lock. A crash between append and
 * publication can leave unreachable history, never a link to unwritten data. */
static void
invalidate_page(Relation node,Relation vi,GraphHeader *meta,CoverChange *set,unsigned n)
{
    Address a=address(meta->flags,set[0].vid);
    Buffer b=ReadBuffer(node,a.blk);
    Locator old[100];
    GenericXLogState *wal;
    uint64 link=0;
    Page p;
    if(n>lengthof(old)) GUARD_ERROR("too many NODE changes");
    LockBuffer(b,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);
    if(!node_identity(p,meta,a.blk,meta->nentries)) GUARD_ERROR("invalid NODE for TID publication");
    for(unsigned j=0;j<n;j++){
        Address cur=address(meta->flags,set[j].vid);
        if(cur.blk!=a.blk || (j && set[j-1].vid>=set[j].vid))
            GUARD_ERROR("unordered NODE changes");
        set[j].off=cur.off;
        old[j]=previous_cover(p+cur.off,set+j);
    }
    LockBuffer(b,BUFFER_LOCK_UNLOCK);
    for(unsigned j=0;j<n;){
        unsigned taken;
        uint64 base=append_locators(vi,meta->generation,old+j,n-j,&taken);
        if(!j) link=base;
        if(base!=link+j || !taken) GUARD_ERROR("discontinuous TID history");
        j+=taken;
    }
    wal=GenericXLogStart(node);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    for(unsigned j=0;j<n;j++){
        ItemPointerData tid=set[j].tid;
        char *r=p+set[j].off;
        tid.ip_posid|=PGADJ_DIRTY|set[j].keep;
        memcpy(r,&tid,6);
        s64(r+8,(link+j)|set[j].packed);
    }
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
}

static void
invalidate_cover(Relation node,Relation vi,GraphHeader *meta,uint64 id,ItemPointerData tid,uint16 keep)
{
    CoverChange c={.vid=id,.tid=tid,.keep=keep};
    LockPage(vi,1,ShareLock);
    invalidate_page(node,vi,meta,&c,1);
    UnlockPage(vi,1,ShareLock);
}

static void
locator_open(HeapGate *gate)
{
    if(!gate->vscan){
        MemoryContext old=CurrentMemoryContext;
        if(gate->fetch_owner) MemoryContextSwitchTo(gate->fetch_owner);
        vertex_keys(gate);
        gate->vscan=table_index_fetch_begin(gate->heap);
        gate->vslot=table_slot_create(gate->heap,NULL);
        MemoryContextSwitchTo(old);
        gate->fetch_inits++;
    }
}
static void
locator_close(HeapGate *gate)
{
    if(gate->vscan){
        ExecDropSingleTupleTableSlot(gate->vslot);
        table_index_fetch_end(gate->vscan);
    }
}

/* Old aborted roots can have been recycled or truncated. Never chase
 * ctid manually. Only table AM plus both key checks can select a row. */
static bool
candidate(HeapGate *gate,ItemPointerData tid,uint64 vid,uint16 label,Snapshot snap)
{
    bool again=false,dead=false,null;
    Datum v;
    if(!ItemPointerIsValid(&tid)) return false;
    check_tid(&tid);
    if(ItemPointerGetBlockNumber(&tid)>=gate->blocks) return false;
    table_index_fetch_reset(gate->vscan);
    if(!table_index_fetch_tuple(gate->vscan,&tid,snap,gate->vslot,&again,&dead) || dead)
        return false;
    v=slot_getattr(gate->vslot,gate->vid_att,&null);
    if(null || DatumGetInt64(v)!=vid) return false;
    v=slot_getattr(gate->vslot,gate->label_att,&null);
    return !null && (!label || DatumGetInt32(v)==label);
}
static bool
walk_locators(HeapGate *gate,Relation vi,uint64 gen,uint64 link,uint64 vid,
              uint16 label,Snapshot snap,ItemPointerData *resolved)
{
    while(link){
        Locator e=old_locator(vi,gen,link);
        if(e.vid!=vid) GUARD_ERROR("TID history owner mismatch");
        if(candidate(gate,e.tid,vid,label,snap)){*resolved=e.tid;return true;}
        link=e.prev;
        CHECK_FOR_INTERRUPTS();
    }
    return false;
}
static ItemPointerData
resolve_candidate(HeapGate *gate,ItemPointerData root,uint64 vid,uint16 label)
{
    Snapshot snap=GetActiveSnapshot();
    ItemPointerData resolved=untag(root);
    locator_open(gate);
    if(candidate(gate,resolved,vid,label,snap)) return resolved;
    if(invalidated(root) && gate->node){
        Relation node=gate->node,vi;
        Buffer b=ReadBuffer(node,0);
        GraphHeader m;
        Address a;
        Page p;
        uint64 link;
        bool ok;
        LockBuffer(b,BUFFER_LOCK_SHARE);
        m=*header(BufferGetPage(b));
        UnlockReleaseBuffer(b);
        a=address(m.flags,vid);
        if(!gate->vi) gate->vi=locator_meta(node).peer;
        vi=index_open(gate->vi,AccessShareLock);
        LockPage(vi,0,ShareLock);
        b=ReadBuffer(node,a.blk);
        LockBuffer(b,BUFFER_LOCK_SHARE);
        p=BufferGetPage(b);
        if(!node_identity(p,&m,a.blk,RelationGetRelid(gate->heap))) GUARD_ERROR("wrong locator NODE");
        memcpy(&root,p+a.off,6);
        link=invalidated(root)?history_link(p+a.off+8):0;
        UnlockReleaseBuffer(b);
        resolved=untag(root);
        ok=candidate(gate,resolved,vid,label,snap) ||
           walk_locators(gate,vi,m.generation,link,vid,label,snap,&resolved);
        UnlockPage(vi,0,ShareLock);
        index_close(vi,AccessShareLock);
        if(ok) return resolved;
    }
    GUARD_ERROR("vertex root is not visible or its identity changed");
    return resolved;
}
