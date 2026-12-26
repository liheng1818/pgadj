/* Shared single-class slot pages. Live RXD writers claim individual slots
 * under the data buffer lock. Only extending the pool requires page 0. */
#include "rxd.h"
#include "access/generic_xlog.h"
#include "storage/lmgr.h"
#include "utils/array.h"
#include "utils/lsyscache.h"
#include "catalog/namespace.h"

static const uint16 classes[XD_CLASSES]={128,192,256,384,512,768,1024,1536,2048,2688,XD_SLOT_MAX};
#define NSLOTS(w) ((BLCKSZ-GRAPH_HEADER_BYTES)/(w))
#define CELL(p,w,i) ((char *)(p)+GRAPH_HEADER_BYTES+(w)*(i))
#define BIT64(i) (UINT64CONST(1)<<(i))

unsigned
pool_width(unsigned used)
{
    unsigned i;
    for(i=0;i<XD_CLASSES;i++) if(used<=classes[i]) return classes[i];
    return 0;
}

void
pool_open(Pool *pool,Oid oid,int role,GraphHeader *node,bool writing)
{
    memset(pool,0,sizeof(*pool));
    pool->r=open_part(oid,role,writing ? AccessExclusiveLock : AccessShareLock);
    pool->meta=check_page(pool->r,0,node->graph,node->generation,role,InvalidOid);
    if(pool->meta.vertex_attr!=node->vertex_attr || pool->meta.stage!=node->stage || pool->meta.flags!=node->flags || pool->meta.marker!=node->marker ||
       pool->meta.creator_xid!=node->creator_xid ||
       pgadj_pool_size(pool->r,&pool->meta)<pool->meta.count ||
       (writing && (pool->r->rd_createSubid==InvalidSubTransactionId || pool->meta.count)))
        GUARD_ERROR("unexpected pool generation or length");
}

/* Slot pages reuse count for width, owner for capacity, nentries for the
 * allocation bitmap and reserved for permanently exhausted generations.
 * Leaf pages use nentries for the owner VID and owner for type_dir. */
bool
pool_identity(Page p,const GraphHeader *m,BlockNumber blk)
{
    GraphHeader *h=header(p);
    PageHeader ph=(PageHeader)p;
    uint64 dead;
    if(!blk || blk>m->count || PageIsNew(p) || PageGetPageSize(p)!=BLCKSZ ||
       PageGetPageLayoutVersion(p)!=PG_PAGE_LAYOUT_VERSION ||
       ph->pd_lower!=BLCKSZ || ph->pd_upper!=BLCKSZ || ph->pd_special!=BLCKSZ ||
       h->magic!=GRAPH_MAGIC || h->version!=GRAPH_FORMAT || h->stage!=m->stage ||
       h->role!=m->role || h->flags!=m->flags || h->block!=blk ||
       h->pagesize!=BLCKSZ || h->generation!=m->generation || h->graph!=m->graph ||
       h->self!=m->self || h->marker!=m->marker || h->system_id!=m->system_id ||
       h->db!=m->db || h->space!=m->space || h->fileno!=m->fileno ||
       h->creator_xid!=m->creator_xid || m->flags<C32 || m->flags>W64) return false;
    dead=g64((char *)h->reserved);
    if(h->kind==DPAIR_PAGE){
        unsigned split=g32((char *)h->reserved),fmt=g32((char *)h->reserved+4);
        return m->role==DENSE && h->nentries && h->nentries<=h->marker &&
               h->owner>=2 && h->owner<=65534 && !(h->owner&1) &&
               split && split<h->count && (fmt==0 || (fmt==SHORT_LEAF && covered(m,h->owner))) &&
               h->count<=(fmt ? SHORT_CAP : GROUP_CAP(m,h->owner));
    }
    if(h->kind>=DLEAF_PAGE && h->kind<=DDIR_LEAF){
        uint32 next=g32((char *)h->reserved),level=g32((char *)h->reserved+4);
        if(m->role!=DENSE || !h->nentries || h->nentries>h->marker || !h->count)
            return false;
        if(h->kind==DDIR_ROOT || h->kind==DDIR_LEAF)
            return h->owner==1 && !dead && h->count<=(h->kind==DDIR_ROOT ? ROOT_CAP : DIR_CAP);
        if(h->owner<2 || h->owner>65535) return false;
        if(h->kind==DLEAF_PAGE){
            if(level && (level!=SHORT_LEAF || !covered(m,h->owner))) return false;
            return h->count<=(level ? SHORT_CAP : GROUP_CAP(m,h->owner)) &&
                   (!next || (next>blk && next<=m->count));
        }
        return !next && level>=1 && level<=8 && h->count>=2 && h->count<=BRANCH_CAP(m->flags);
    }
    if(h->kind!=(m->role==RXD ? RXD_PAGE : DDIR_PAGE) ||
       (h->count>XD_BUDGET && (m->role!=RXD || !coverage(m))) ||
       !h->count || pool_width(h->count)!=h->count || h->owner!=NSLOTS(h->count)) return false;
    return !(dead&h->nentries) && !((dead|h->nentries)>>h->owner);
}

Buffer
pool_get(Pool *pool,BlockNumber blk,int mode)
{
    Buffer b;
    if(!blk || blk>pool->meta.count) GUARD_ERROR("reference outside pool");
    b=ReadBuffer(pool->r,blk);
    LockBuffer(b,mode);
    if(!pool_identity(BufferGetPage(b),&pool->meta,blk)) GUARD_ERROR("invalid pool page");
    return b;
}

/* The writer takes the metapage lock before physical extension. A
 * crash before WAL publication can leave one zero tail page. Never expose
 * it and reuse it on the next extension. */
uint32
pgadj_pool_size(Relation r,GraphHeader *expected)
{
    Buffer b=ReadBuffer(r,0);
    uint32 n,len;
    LockBuffer(b,BUFFER_LOCK_SHARE);
    n=header(BufferGetPage(b))->count;
    len=RelationGetNumberOfBlocks(r);
    if(n<expected->count || len<n+1 || len>n+2) GUARD_ERROR("invalid pool length");
    if(len==n+2){
        Buffer tail=ReadBuffer(r,n+1);
        LockBuffer(tail,BUFFER_LOCK_SHARE);
        if(!PageIsNew(BufferGetPage(tail))) GUARD_ERROR("unpublished nonzero page");
        UnlockReleaseBuffer(tail);
    }
    UnlockReleaseBuffer(b);
    return n;
}

static BlockNumber
append_page(Pool *pool,int kind,unsigned count,unsigned owner,uint64 value,
            const char *first,unsigned used)
{
    GraphHeader h=pool->meta;
    Buffer b;
    GenericXLogState *wal;
    Page p;
    if(h.count>=MaxBlockNumber) GUARD_ERROR("pool exhausted");
    h.block=++pool->meta.count;
    /* The data page owns this union, its initial bitmap/links must be empty. */
    h.vertex_attr=0;
    h.kind=kind;
    h.count=count;
    h.owner=owner;
    h.nentries=value;
    if(pool->live){
        Buffer fresh;
        b=ReadBuffer(pool->r,0);
        LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
        if(header(BufferGetPage(b))->count!=h.block-1) GUARD_ERROR("conflicting pool writers");
        fresh=ReadBuffer(pool->r,RelationGetNumberOfBlocks(pool->r)==h.block ? P_NEW : h.block);
        LockBuffer(fresh,BUFFER_LOCK_EXCLUSIVE);
        if(BufferGetBlockNumber(fresh)!=h.block || !PageIsNew(BufferGetPage(fresh)))
            GUARD_ERROR("invalid pool tail");
        wal=GenericXLogStart(pool->r);
        p=GenericXLogRegisterBuffer(wal,fresh,GENERIC_XLOG_FULL_IMAGE);
        PageInit(p,BLCKSZ,0);
        ((PageHeader)p)->pd_lower=BLCKSZ;
        memcpy(header(p),&h,sizeof(h));
        /* Publish the first RXD slot and the new length in one record.
         * Once the page is visible, another allocator can fill it. */
        if(first){
            Assert(kind==RXD_PAGE && value==1 && used<=count);
            memcpy(CELL(p,count,0),first,used);
            s16(CELL(p,count,0)+8,1);
        }
        p=GenericXLogRegisterBuffer(wal,b,0);
        header(p)->count=h.block;
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(fresh);
        UnlockReleaseBuffer(b);
        return h.block;
    }
    write_page(pool->r,P_NEW,&h);
    b=ReadBuffer(pool->r,0);
    wal=GenericXLogStart(pool->r);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    if(header(p)->count!=h.block-1) GUARD_ERROR("invalid pool extension order");
    header(p)->count=h.block;
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    return h.block;
}

BlockNumber
pool_add(Pool *pool,int kind,unsigned count,unsigned owner,uint64 value)
{
    return append_page(pool,kind,count,owner,value,NULL,0);
}

static bool
place(Pool *pool,BlockNumber blk,unsigned width,const char *bytes,unsigned used,GraphRef *ref)
{
    GenericXLogState *wal=GenericXLogStart(pool->r);
    Buffer b=pool_get(pool,blk,BUFFER_LOCK_EXCLUSIVE);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    unsigned i;
    uint64 unavailable=h->nentries|g64((char *)h->reserved);
    if((h->kind==RXD_PAGE || h->kind==DDIR_PAGE) && h->count==width){
        for(i=0;i<h->owner;i++){
            char *dest;
            uint16 gen;
            if(unavailable&BIT64(i)) continue;
            gen=g16(CELL(p,width,i)+8);
            if(gen==PG_UINT16_MAX) GUARD_ERROR("unquarantined exhausted slot");
            p=GenericXLogRegisterBuffer(wal,b,0);
            dest=CELL(p,width,i);
            memset(dest,0,width);
            memcpy(dest,bytes,used);
            s16(dest+8,gen+1);
            header(p)->nentries|=BIT64(i);
            *ref=(GraphRef){blk,i,gen+1};
            GenericXLogFinish(wal);
            UnlockReleaseBuffer(b);
            return true;
        }
    }
    GenericXLogAbort(wal);
    UnlockReleaseBuffer(b);
    return false;
}

#include "rxd_stats.inc"
#include "reuse.inc"

/* Dense also reserves consecutive ranges. RXD takes this lock only after
 * exhausting its known pages. Private builds already own the relation. */
void
pool_reserve_begin(Pool *pool)
{
    if(!pool->live) return;
    LockPage(pool->r,0,ExclusiveLock);
    pool->meta.count=pgadj_pool_size(pool->r,&pool->meta);
}

void
pool_reserve_end(Pool *pool)
{
    if(pool->live) UnlockPage(pool->r,0,ExclusiveLock);
}

static GraphRef
write_slot(Pool *pool,const char *bytes,unsigned used)
{
    unsigned width=pool_width(used),k;
    GraphRef ref;
    BlockNumber blk;
    if(!width || used<16 || g16(bytes+14)!=used || !g64(bytes) || g64(bytes)>pool->meta.marker)
        GUARD_ERROR("invalid pool write");
    for(k=0;k<XD_CLASSES && classes[k]!=width;k++);
    if(k==XD_CLASSES) GUARD_ERROR("unknown slot class");
    if(pool->live && pool->meta.role==RXD) rxd_count(pool,k,RX_REQUEST,1);
    /* A failed RXD probe is local to this request. In particular the
     * other endpoint of an edge may already find a claimable row. */
    if(pool->live && (pool->meta.role==RXD || !pool->missed[k])){
        if(reuse_cell(pool,k,bytes,used,&ref)) return ref;
        if(pool->meta.role==DENSE) pool->missed[k]=true;
    }
    /* In an unpublished append-only build all older pages of a class
     * preceding its last hint are full. A cold hint triggers a bitmap search. */
    blk=pool->hints[k];
    if(pool->live && !blk) blk=pool->meta.count>12?pool->meta.count-11:1;
    else if(!pool->live && (!blk || pool->r->rd_createSubid==InvalidSubTransactionId)) blk=1;
    if(pool->live && pool->meta.role==RXD){
        BlockNumber spare=rxd_spare(pool,k);
        if(spare && spare<blk && spare<=pool->meta.count){
            bool ok=place(pool,spare,width,bytes,used,&ref);
            rxd_note_page(pool,k,spare,ok,RX_BITMAP);
            if(ok) return ref;
        }
    }
    for(;;){
        for(;blk<=pool->meta.count;blk++){
            CHECK_FOR_INTERRUPTS();
            if(place(pool,blk,width,bytes,used,&ref)){
                if(pool->live && pool->meta.role==RXD) rxd_note_page(pool,k,blk,true,RX_BITMAP);
                pool->hints[k]=blk;
                return ref;
            }
        }
        if(!pool->live || pool->meta.role!=RXD) break;

        /* No data buffer locks are held here. Recheck after waiting for
         * an extender, then probe any newly published pages outside the
         * heavyweight lock before trying to extend again. */
        pool_reserve_begin(pool);
        if(blk<=pool->meta.count){
            pool_reserve_end(pool);
            continue;
        }
        blk=append_page(pool,RXD_PAGE,width,NSLOTS(width),1,bytes,used);
        pool_reserve_end(pool);
        rxd_note_page(pool,k,blk,true,RX_EXTEND);
        pool->hints[k]=blk;
        return (GraphRef){blk,0,1};
    }
    blk=pool_add(pool,pool->meta.role==RXD ? RXD_PAGE : DDIR_PAGE,width,NSLOTS(width),0);
    if(!place(pool,blk,width,bytes,used,&ref)) GUARD_ERROR("new slot page was full");
    pool->hints[k]=blk;
    return ref;
}

GraphRef
pool_write(Pool *pool,const char *bytes,unsigned used)
{
    GraphRef ref;
    if(pool->meta.role==RXD) return write_slot(pool,bytes,used);
    pool_reserve_begin(pool);
    ref=write_slot(pool,bytes,used);
    pool_reserve_end(pool);
    return ref;
}

const char *
pool_slot(Pool *pool,GraphRef ref,uint64 vid,Buffer *pin,unsigned *size)
{
    Buffer b=pool_get(pool,ref.block,BUFFER_LOCK_SHARE);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    unsigned width=h->count;
    const char *src;
    if((h->kind!=DDIR_PAGE && h->kind!=RXD_PAGE) || ref.slot>=h->owner || !(h->nentries&BIT64(ref.slot)) ||
       !ref.gen) GUARD_ERROR("invalid or free graph slot");
    src=CELL(p,width,ref.slot);
    if(g64(src)!=vid || g16(src+8)!=ref.gen) GUARD_ERROR("wrong owner or stale graph slot");
    *pin=b;
    *size=width;
    return src;
}

/* For an unlinked slot after all reader pins have drained. The only
 * current caller is the isolated concurrent allocator exercise. The SQL
 * graph remains immutable and drops whole generations on rebuild. */
void
pool_retire(Pool *pool,GraphRef ref,uint64 vid)
{
    GenericXLogState *wal;
    Buffer b;
    Page p;
    GraphHeader *h;
    char *cell;
    unsigned k;
    LockPage(pool->r,0,ExclusiveLock);
    wal=GenericXLogStart(pool->r);
    b=pool_get(pool,ref.block,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    h=header(p);
    if((h->kind!=DDIR_PAGE && h->kind!=RXD_PAGE) || ref.slot>=h->owner || !(h->nentries&BIT64(ref.slot)))
        GUARD_ERROR("not a live slot");
    cell=CELL(p,h->count,ref.slot);
    if(!ref.gen || g64(cell)!=vid || g16(cell+8)!=ref.gen)
        GUARD_ERROR("stale retirement");
    memset(cell,0,h->count);
    s16(cell+8,ref.gen);
    h->nentries&=~BIT64(ref.slot);
    if(ref.gen==PG_UINT16_MAX)
        s64((char *)h->reserved,g64((char *)h->reserved)|BIT64(ref.slot));
    for(k=0;k<XD_CLASSES;k++) if(classes[k]==h->count) pool->hints[k]=0;
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
}

#ifdef PGADJ_TEST
/* Exercise the real allocator on an unlinked scratch relation. Never retire
 * entries from a published graph. A ShareLock pins a reader until xact end. */
PG_FUNCTION_INFO_V1(pgadj_test_pool);
Datum pgadj_test_pool(PG_FUNCTION_ARGS)
{
    Pool pool={0};
    int op=PG_GETARG_INT32(1),owner=PG_GETARG_INT32(2);
    GraphRef ref={PG_GETARG_INT32(3),PG_GETARG_INT32(4),PG_GETARG_INT32(5)};
    char slot[XD_BUDGET]={0};
    Datum result[3];
    admin_only();
    pool.r=open_part(PG_GETARG_OID(0),RXD,RowExclusiveLock);
    if(strcmp(RelationGetRelationName(pool.r),"pgadj_scratch_pool") ||
       get_rel_namespace(RelationGetRelid(pool.r))==get_namespace_oid("pgadj",false))
        GUARD_ERROR("scratch pool required");
    LockPage(pool.r,0,op==1 ? ShareLock : ExclusiveLock);
    pool.meta=check_page(pool.r,0,987654321,987654322,RXD,InvalidOid);
    if(pool.meta.flags!=C32 || owner<1 || pool.meta.count+1!=RelationGetNumberOfBlocks(pool.r))
        GUARD_ERROR("invalid test pool");
    if(op==0){
        s64(slot,owner);
        s16(slot+14,128);
        ref=pool_write(&pool,slot,128);
    }else{
        Buffer pin;
        unsigned width;
        (void)pool_slot(&pool,ref,owner,&pin,&width);
        UnlockReleaseBuffer(pin);
        if(op==2 || op==3){
            if(op==3){
                /* Jump to the penultimate generation; eligibility, final
                 * allocation and quarantine go through the regular code. */
                GenericXLogState *wal=GenericXLogStart(pool.r);
                Buffer b=pool_get(&pool,ref.block,BUFFER_LOCK_EXCLUSIVE);
                Page p=GenericXLogRegisterBuffer(wal,b,0);
                ref.gen=PG_UINT16_MAX-1;
                s16(CELL(p,header(p)->count,ref.slot)+8,ref.gen);
                GenericXLogFinish(wal);
                UnlockReleaseBuffer(b);
            }
            pool_retire(&pool,ref,owner);
        }else if(op!=1) GUARD_ERROR("unknown pool operation");
    }
    relation_close(pool.r,NoLock);
    result[0]=Int32GetDatum(ref.block);
    result[1]=Int32GetDatum(ref.slot);
    result[2]=Int32GetDatum(ref.gen);
    PG_RETURN_ARRAYTYPE_P(construct_array_builtin(result,3,INT4OID));
}
#endif

#ifdef PGADJ_TEST
PG_FUNCTION_INFO_V1(pgadj_test_xd_fault);
Datum pgadj_test_xd_fault(PG_FUNCTION_ARGS)
{
    int fault=PG_GETARG_INT32(1);
    Relation r;
    Buffer b;
    GenericXLogState *wal;
    Page p;
    char *s;
    int role=fault==15 ? DENSE : RXD;
    admin_only();
    r=open_part(PG_GETARG_OID(0),role,AccessExclusiveLock);
    if(r->rd_createSubid==InvalidSubTransactionId || RelationGetNumberOfBlocks(r)<2)
        GUARD_ERROR("faults require an unpublished pool");
    wal=GenericXLogStart(r);
    b=ReadBuffer(r,1);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    s=(char *)p+GRAPH_HEADER_BYTES;
    if(role==RXD && (header(p)->kind!=RXD_PAGE || header(p)->count<128))
        GUARD_ERROR("expected slot page");
    switch(fault){
        case 1: s64(s,2); break;
        case 2: s16(s+8,2); break;
        case 3: s16(s+10,65535); break;
        case 4: s16(s+12,65535); break;
        case 5: s16(s+14,65535); break;
        case 6: s16(s+18,65535); break;
        case 7: s16(s+20,65535); break;
        case 8: s16(s+22,1); break;
        case 9: s16(s+24,g16(s+16)); break;
        case 10: header(p)->nentries=0; break;
        case 11: header(p)->count=127; break;
        case 12: header(p)->generation++; break;
        case 13: header(p)->role=DENSE; break;
        case 14: s16(s+26,g16(s+18)); break;
        case 15: header(p)->nentries++; break;
        case 16: s[header(p)->count-1]=42; break;
        case 17:
            if(g16(s+18)>header(p)->count-24) GUARD_ERROR("bad fixture");
            s16(s+g16(s+18)+22,0);
            break;
        case 18: case 19: case 20: case 21: case 22:
        {
            /* Only the isolated test build can mutate a new pool. */
            unsigned l=header(p)->flags,w=layouts[l].edge_width,k=layouts[l].key_width;
            unsigned off=g16(s+18);
            char *first=s+Min(off,header(p)->count);
            if(g16(s+20)<2 || off+2*w>header(p)->count) GUARD_ERROR("bad group fixture");
            if(fault==18) memset(first,0,k);
            if(fault==19) memset(first+k,0,k);
            if(fault==20) memset(first+2*k,0,6);
            if(fault==21) memcpy(first+w,first,w);
            if(fault==22) s16(first+w-2,0);
            break;
        }
        default: GUARD_ERROR("unknown RXD fault");
    }
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    relation_close(r,NoLock);
    PG_RETURN_VOID();
}
#endif
