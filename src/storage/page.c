/* All stores are regular, logged relations. Marker writes are test-only. */
#include "rxd.h"
#include "utils/builtins.h"
#include "utils/array.h"
#include "access/xact.h"
#ifdef PGADJ_TEST
#include "utils/guc.h"
#include "utils/fmgrprotos.h"
#endif
#include "access/xlog.h"
#include "access/xlogutils.h"
#include "catalog/storage.h"
#include "catalog/pg_tablespace_d.h"
#include "catalog/dependency.h"
#include "storage/procarray.h"
#include "utils/array.h"
#include "utils/lsyscache.h"
#include "utils/relfilenumbermap.h"
#include "access/generic_xlog.h"
#include "storage/lmgr.h"
#include "storage/smgr.h"
#include "catalog/pg_am_d.h"
#include "pgstat.h"
PG_MODULE_MAGIC;

const GraphLayout layouts[3] = {
    {1,NODE_WIDTH_C32,16,4,BLCKSZ,2048,0,0}, /* A control-only regression fixture */
    {2,NODE_WIDTH_C32,16,4,BLCKSZ,2048,0,0},
    {3,NODE_WIDTH_W64,24,8,BLCKSZ,2048,0,0}
};
static bool
valid_layout(Page p,const GraphHeader *h)
{
    GraphLayout expected;
    uint32 cover=coverage(h);
    if(h->flags>W64 || !valid_cover(cover) || (!h->flags && cover) ||
       h->vertex_attr>MaxHeapAttributeNumber || (!h->flags && h->vertex_attr) ||
       h->stage!=page_tag(h->flags,cover,h->vertex_attr)) return false;
    expected=layouts[h->flags];
    expected.coverage_hash=cover;
    expected.vertex_column=h->vertex_attr;
    return !memcmp((char *)p+GRAPH_HEADER_BYTES,&expected,sizeof(expected));
}

void
write_page(Relation r, BlockNumber blk, const GraphHeader *h)
{
    Buffer b = ReadBuffer(r, blk);
    GenericXLogState *wal;
    Page p;
    wal = GenericXLogStart(r);
    LockBuffer(b, BUFFER_LOCK_EXCLUSIVE);
    if (BufferGetBlockNumber(b)!=h->block || !PageIsNew(BufferGetPage(b)))
        GUARD_ERROR("expected a new graph page at the requested block");
    p = GenericXLogRegisterBuffer(wal,b,GENERIC_XLOG_FULL_IMAGE);
    PageInit(p, BLCKSZ, 0);
    ((PageHeader)p)->pd_lower = BLCKSZ;
    memcpy(header(p),h,sizeof(*h));
    if(h->kind==META_PAGE){
        GraphLayout desc=layouts[h->flags];
        desc.coverage_hash=coverage(h);
        desc.vertex_column=h->vertex_attr;
        memcpy((char *)p+GRAPH_HEADER_BYTES,&desc,sizeof(desc));
    }
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
}
void
graph_meta_init(Relation r, int64 graph, int64 gen, int role, Oid owner, uint64 entries, int layout, int64 maxvid, uint32 cover, uint32 vertex_attr)
{
    GraphHeader h = {0};
    if (vertex_attr>MaxHeapAttributeNumber || !valid_cover(cover) || (!layout && (cover || vertex_attr)) || layout<CONTROL || layout>W64 || maxvid<0 || graph<=0 || gen<=0 || role<NODE || role>EDGE_BIND ||
        r->rd_rel->relpersistence!=RELPERSISTENCE_PERMANENT || RelationGetNumberOfBlocks(r)!=0)
        GUARD_ERROR("invalid storage initialization");
#ifndef PGADJ_TEST
    if (layout==CONTROL) GUARD_ERROR("control-only layout requires the A regression build");
#endif
    h.magic=GRAPH_MAGIC;
    h.version=GRAPH_FORMAT;
    h.role=role;
    h.kind=META_PAGE;
    h.graph=graph;
    h.generation=gen;
    h.owner=owner;
    h.self=RelationGetRelid(r);
    h.nentries=entries;
    h.system_id=GetSystemIdentifier();
    h.creator_xid=U64FromFullTransactionId(GetTopFullTransactionId());
    h.db=MyDatabaseId;
    h.space=r->rd_locator.spcOid;
    h.fileno=r->rd_locator.relNumber;
    h.flags=layout;
    h.vertex_attr=vertex_attr;
    h.stage=page_tag(layout,cover,vertex_attr);
    h.marker=maxvid;
    h.pagesize=BLCKSZ;
    write_page(r,P_NEW,&h);
}
Relation
open_part(Oid id,int role,LOCKMODE mode)
{
    Relation r;
    bool store=role>=NODE && role<=DENSE;
    if(role<NODE || role>EDGE_BIND) GUARD_ERROR("unknown store role");
    r=try_relation_open(id,mode);
    if (!r || r->rd_rel->relpersistence!=RELPERSISTENCE_PERMANENT ||
        (store && (r->rd_rel->relkind!=RELKIND_RELATION ||
                   r->rd_rel->relam!=get_table_am_oid("pgadj_store",false))) ||
        (!store && (r->rd_rel->relkind!=RELKIND_INDEX ||
                    r->rd_rel->relam!=get_index_am_oid("pgadj_bind",false))))
        GUARD_ERROR("missing or incompatible graph member");
    return r;
}
GraphHeader
check_page(Relation r,BlockNumber blk,int64 graph,int64 gen,int role,Oid owner)
{
    GraphHeader h;
    Buffer b;
    Page p;
    if (blk>=RelationGetNumberOfBlocks(r)) GUARD_ERROR("missing graph page");
    b=ReadBuffer(r,blk);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);
    memcpy(&h,header(p),sizeof(h));
    if((blk==0 && !valid_layout(p,&h)) ||
       PageIsNew(p) || PageGetPageSize(p)!=BLCKSZ || PageGetPageLayoutVersion(p)!=PG_PAGE_LAYOUT_VERSION ||
       ((PageHeader)p)->pd_lower!=BLCKSZ || ((PageHeader)p)->pd_upper!=BLCKSZ ||
       ((PageHeader)p)->pd_special!=BLCKSZ || h.magic!=GRAPH_MAGIC || h.version!=GRAPH_FORMAT ||
       h.role!=role || h.kind!=(blk?TEST_BOUNDARY_PAGE:META_PAGE) ||
       h.generation!=gen || h.graph!=graph || h.block!=blk || h.pagesize!=BLCKSZ ||
       h.owner!=owner || h.self!=RelationGetRelid(r) || (blk && h.stage!=0x080a0001) ||
       h.system_id!=GetSystemIdentifier() || h.db!=MyDatabaseId ||
       h.space!=r->rd_locator.spcOid || h.fileno!=r->rd_locator.relNumber)
        GUARD_ERROR("graph page identity or generation mismatch");
    UnlockReleaseBuffer(b);
    return h;
}
PG_FUNCTION_INFO_V1(pgadj_initialize);
Datum
pgadj_initialize(PG_FUNCTION_ARGS)
{
    int role=PG_GETARG_INT32(3);
    Relation r;
    admin_only();
    if(role<NODE || role>DENSE) GUARD_ERROR("invalid internal store");
    r=open_part(PG_GETARG_OID(0),role,AccessExclusiveLock);
    graph_meta_init(r,PG_GETARG_INT64(1),PG_GETARG_INT64(2),role,InvalidOid,role==NODE ? PG_GETARG_OID(6) : 0,PG_GETARG_INT32(4),PG_GETARG_INT64(5),PG_GETARG_INT32(7),PG_GETARG_INT32(8));
    relation_close(r,NoLock);
#ifdef PGADJ_TEST
    if(role==NODE) {
        const char *pause=GetConfigOptionByName("pgadj.pause_node",NULL,true);
        if(pause && !strcmp(pause,"on"))
            (void) DirectFunctionCall1(pg_sleep,Float8GetDatum(60.0));
    }
#endif
    PG_RETURN_VOID();
}
PG_FUNCTION_INFO_V1(pgadj_validate);
Datum
pgadj_validate(PG_FUNCTION_ARGS)
{
    int role=PG_GETARG_INT32(3);
    Oid owner=PG_GETARG_OID(4);
    Relation r;
    GraphHeader h;
    uint32 cov=PG_GETARG_INT32(7);
    uint32 vattr=PG_GETARG_INT32(8);
    int nkeys=role==VERTEX_BIND ? 2 : 4;
    uint32 inc=role==VERTEX_BIND ? vattr : cov>>16;
    ArrayType *extra=role==VERTEX_BIND && PG_NARGS()>9?PG_GETARG_ARRAYTYPE_P(9):NULL;
    int nattrs=extra && ARR_NDIM(extra) ? 3 : 0;
    admin_only();
    r=open_part(PG_GETARG_OID(0),role,AccessShareLock);
    if(role>=VERTEX_BIND && (!r->rd_index || !r->rd_index->indisvalid ||
        !r->rd_index->indisready || !r->rd_index->indislive ||
        r->rd_index->indrelid!=owner || r->rd_index->indnatts!=nkeys+(inc!=0)+nattrs ||
        r->rd_index->indnkeyatts!=nkeys ||
        (inc && r->rd_index->indkey.values[nkeys]!=inc)))
        GUARD_ERROR("invalid heap binding");
    if(nattrs){
        Datum *names;
        bool *nulls;
        int count,j;
        deconstruct_array(extra,TEXTOID,-1,false,TYPALIGN_INT,&names,&nulls,&count);
        if(count!=3) GUARD_ERROR("invalid NODE payload length");
        for(j=0;j<3;j++)
            if(nulls[j] || get_attnum(owner,TextDatumGetCString(names[j]))!=
               r->rd_index->indkey.values[nkeys+(inc!=0)+j])
                GUARD_ERROR("invalid NODE payload binding");
    }
    h=check_page(r,0,PG_GETARG_INT64(1),PG_GETARG_INT64(2),role,owner);
    if(h.vertex_attr!=vattr || coverage(&h)!=cov || h.flags!=PG_GETARG_INT32(5) || h.marker!=PG_GETARG_INT64(6) ||
       (h.flags && ((role==RXD || role==DENSE) ? pgadj_pool_size(r,&h)<h.count :
          role==VERTEX_BIND ? !pgadj_tid_log_valid(r,&h) :
          RelationGetNumberOfBlocks(r)-1!=(role==NODE ? node_last(h.flags,h.marker) : 0))))
        GUARD_ERROR("layout, high water mark or relation length mismatch");
    relation_close(r,NoLock);
    PG_RETURN_INT64((int64)h.nentries);
}

#ifdef PGADJ_TEST
/* A02 only. Leave sparse holes never interpreted as data, in a disposable
 * relation. No filesystem paths, truncation, or arbitrary page numbers. */
PG_FUNCTION_INFO_V1(pgadj_test_boundary);
Datum
pgadj_test_boundary(PG_FUNCTION_ARGS)
{
    int role=PG_GETARG_INT32(3);
    int64 graph=PG_GETARG_INT64(1), gen=PG_GETARG_INT64(2);
    bool extend=PG_GETARG_BOOL(4);
    Relation r;
    GraphHeader h;
    BlockNumber blk;
    int64 sum=0;
    admin_only();
    if (role<NODE || role>DENSE || RELSEG_SIZE!=131072) GUARD_ERROR("invalid boundary test");
    r=open_part(PG_GETARG_OID(0),role,AccessExclusiveLock);
    h=check_page(r,0,graph,gen,role,InvalidOid);
    if(extend){
        PGAlignedBlock zero;
        if (RelationGetNumberOfBlocks(r)!=1) GUARD_ERROR("boundary fixture must be fresh");
        memset(zero.data,0,BLCKSZ);
        LockRelationForExtension(r,ExclusiveLock);
        smgrextend(RelationGetSmgr(r),MAIN_FORKNUM,RELSEG_SIZE-1,zero.data,false);
        UnlockRelationForExtension(r,ExclusiveLock);
    }
    for(blk=RELSEG_SIZE-1;blk<=RELSEG_SIZE+1;blk++){
        uint64 expected=role*1000000ULL+blk;
        if (extend){
            h.kind=TEST_BOUNDARY_PAGE;
            h.block=blk;
            h.marker=expected;
            write_page(r,blk==RELSEG_SIZE-1?blk:P_NEW,&h);
        }
        h=check_page(r,blk,graph,gen,role,InvalidOid);
        if(h.marker!=expected) GUARD_ERROR("wrong boundary marker");
        sum+=h.marker;
    }
    relation_close(r,NoLock);
    PG_RETURN_INT64(sum);
}
/* Exercise real autovacuum workers without inventing heap tuples. */
PG_FUNCTION_INFO_V1(pgadj_test_notify);
Datum pgadj_test_notify(PG_FUNCTION_ARGS)
{
    Relation r;
    admin_only();
    r=open_part(PG_GETARG_OID(0),NODE,RowExclusiveLock);
    pgstat_count_heap_insert(r,100);
    relation_close(r,NoLock);
    PG_RETURN_VOID();
}
#endif

/* Each private store depends on both heap bindings. Coordinated disposal
 * removes stores first, then the bindings. Never edit pg_depend directly. */
PG_FUNCTION_INFO_V1(pgadj_link);
Datum
pgadj_link(PG_FUNCTION_ARGS)
{
    ObjectAddress child, parent;
    int i;
    admin_only();
    ObjectAddressSet(child,RelationRelationId,PG_GETARG_OID(0));
    for(i=1;i<=2;i++){
        ObjectAddressSet(parent,RelationRelationId,PG_GETARG_OID(i));
        recordDependencyOn(&child,&parent,DEPENDENCY_NORMAL);
    }
    PG_RETURN_VOID();
}

/* Only for checksummed members in pg_default. B also checks every fixed page.
 * Inspect using PostgreSQL's storage manager, never by unlinking a path.
 * A catalog serialization lock is mandatory even for candidate discovery. */
static bool
unpublished(RelFileNumber fileno,GraphHeader *h)
{
    RelFileLocator loc={DEFAULTTABLESPACE_OID,MyDatabaseId,fileno};
    Relation fake;
    SMgrRelation smgr;
    PGAlignedBlock raw;
    Page p=(Page)raw.data;
    bool failed=false;
    TransactionId xid;
    BlockNumber nb,blk;
    if (!CheckRelationOidLockedByMe(RelationRelationId,ShareRowExclusiveLock,true) ||
        MyDatabaseTableSpace!=DEFAULTTABLESPACE_OID || !DataChecksumsEnabled() ||
        RecoveryInProgress() || XactReadOnly)
        GUARD_ERROR("recovery requires catalog lock, checksums and pg_default");
    if (fileno<FirstNormalObjectId ||
        OidIsValid(RelidByRelfilenumber(DEFAULTTABLESPACE_OID,fileno))) return false;
    fake=CreateFakeRelcacheEntry(loc);
    smgr=RelationGetSmgr(fake);
    if (!smgrexists(smgr,MAIN_FORKNUM) || (nb=smgrnblocks(smgr,MAIN_FORKNUM))==0 ||
        smgrexists(smgr,INIT_FORKNUM) || smgrexists(smgr,FSM_FORKNUM) ||
        smgrexists(smgr,VISIBILITYMAP_FORKNUM)){
        FreeFakeRelcacheEntry(fake);
        return false;
    }
    smgrread(smgr,MAIN_FORKNUM,0,raw.data);
    FreeFakeRelcacheEntry(fake);
    memcpy(h,header(p),sizeof(*h));
    if(!valid_layout(p,h) ||
       h->magic!=GRAPH_MAGIC || h->version!=GRAPH_FORMAT ||
       h->kind!=META_PAGE || h->role<NODE || h->role>EDGE_BIND ||
       h->system_id!=GetSystemIdentifier() || h->db!=MyDatabaseId ||
       h->space!=loc.spcOid || h->fileno!=fileno || h->block ||
       h->pagesize!=BLCKSZ || !h->self || get_rel_name(h->self)!=NULL ||
       (h->role<=DENSE && h->owner) || (h->role>DENSE && !h->owner) ||
       !h->graph || !h->generation || !h->creator_xid ||
       PageGetPageSize(p)!=BLCKSZ || PageGetPageLayoutVersion(p)!=PG_PAGE_LAYOUT_VERSION ||
       ((PageHeader)p)->pd_lower!=BLCKSZ || ((PageHeader)p)->pd_upper!=BLCKSZ ||
       ((PageHeader)p)->pd_special!=BLCKSZ ||
       !PageIsVerified(p,0,0,&failed) || failed) return false;
    xid=(TransactionId)h->creator_xid;
    /* Never infer abort just from an unknown, old, or future xid. The SQL
     * coordinator additionally requires pg_xact_status(full_xid)='aborted'. */
    if(!TransactionIdIsNormal(xid) ||
       h->creator_xid>=U64FromFullTransactionId(ReadNextFullTransactionId()) ||
       U64FromFullTransactionId(ReadNextFullTransactionId())-h->creator_xid>100000 ||
       TransactionIdIsInProgress(xid) || TransactionIdDidCommit(xid))
        return false;
    if(!h->flags || h->role>DENSE) return nb==1;
    if(h->marker>PG_INT64_MAX || (h->flags==C32 && h->marker>PG_UINT32_MAX) ||
       (h->marker && h->marker/((BLCKSZ-GRAPH_HEADER_BYTES)/layouts[h->flags].node_width)>=MaxBlockNumber) ||
       nb-1!=(h->role==NODE ? node_last(h->flags,h->marker) : h->count)) return false;
    fake=CreateFakeRelcacheEntry(loc);
    smgr=RelationGetSmgr(fake);
    for(blk=1;blk<nb;blk++){
        CHECK_FOR_INTERRUPTS();
        smgrread(smgr,MAIN_FORKNUM,blk,raw.data);
        if(!PageIsVerified(p,blk,0,&failed) || failed ||
           !(h->role==NODE ? node_identity(p,h,blk,(Oid)h->nentries) : pool_identity(p,h,blk))){
            FreeFakeRelcacheEntry(fake);
            return false;
        }
    }
    FreeFakeRelcacheEntry(fake);
    return true;
}
PG_FUNCTION_INFO_V1(pgadj_orphan_info);
Datum pgadj_orphan_info(PG_FUNCTION_ARGS)
{
    GraphHeader h;
    Datum data[5];
    admin_only();
    if(!unpublished(PG_GETARG_OID(0),&h)) PG_RETURN_NULL();
    data[0]=Int64GetDatum(h.graph);
    data[1]=Int64GetDatum(h.generation);
    data[2]=Int64GetDatum(h.creator_xid);
    data[3]=Int64GetDatum(h.role);
    data[4]=Int64GetDatum(h.flags);
    PG_RETURN_ARRAYTYPE_P(construct_array_builtin(data,5,INT8OID));
}
PG_FUNCTION_INFO_V1(pgadj_retire);
Datum pgadj_retire(PG_FUNCTION_ARGS)
{
    GraphHeader h;
    Oid fileno=PG_GETARG_OID(0);
    RelFileLocator loc={DEFAULTTABLESPACE_OID,MyDatabaseId,fileno};
    Relation fake;
    admin_only();
    if(!unpublished(fileno,&h) || h.graph!=PG_GETARG_INT64(1) ||
        h.generation!=PG_GETARG_INT64(2) || h.creator_xid!=PG_GETARG_INT64(3) ||
        h.role!=PG_GETARG_INT32(4))
        GUARD_ERROR("unverified recovery target");
    fake=CreateFakeRelcacheEntry(loc);
    (void) GetTopTransactionId(); /* pending deletes must be WAL logged */
    RelationDropStorage(fake);
    FreeFakeRelcacheEntry(fake);
    PG_RETURN_VOID();
}
