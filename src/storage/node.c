/* pgadj 0.8-D. Fixed-slot store for a frozen pair of heaps. No raw file I/O. */
#include "rxd.h"
#include "port/pg_bitutils.h"
#include "port/pg_bswap.h"
#include "catalog/pg_operator_d.h"
#include "nodes/execnodes.h"
#include "access/table.h"
#include "access/detoast.h"
#include "catalog/pg_am_d.h"
#include "access/generic_xlog.h"
#include "access/tableam.h"
#include "access/htup_details.h"
#include "catalog/storage.h"
#include "storage/lmgr.h"
#include "storage/smgr.h"
#include "utils/builtins.h"
#include "utils/fmgrprotos.h"
#include "utils/lsyscache.h"
#include "utils/snapmgr.h"
#ifdef PGADJ_TEST
#include "utils/guc.h"
#endif

#define INLINE_MAX 3
#define X1_BYTES 32
#define BITMAP_BYTES 16
#define MAP_POS (BLCKSZ-BITMAP_BYTES)
#define NULL_POS (MAP_POS-BITMAP_BYTES)
#define C32_SLOTS ((BLCKSZ-GRAPH_HEADER_BYTES)/NODE_WIDTH_C32)
#define W64_SLOTS ((BLCKSZ-GRAPH_HEADER_BYTES)/NODE_WIDTH_W64)
#define SLOTS(l) ((l)==C32 ? C32_SLOTS : W64_SLOTS)
StaticAssertDecl(C32_SLOTS==100 && W64_SLOTS==77,"NODE addressing");
StaticAssertDecl(sizeof(ItemPointerData)==6, "TID encoding");
StaticAssertDecl(GRAPH_HEADER_BYTES+100*80<=NULL_POS && GRAPH_HEADER_BYTES+77*104<=NULL_POS,"bitmap overlaps slots");
StaticAssertDecl(X1_BYTES+3*16==80 && X1_BYTES+3*24==104,"record widths");

typedef struct Address { BlockNumber blk; unsigned slot,off; } Address;
/* Scratch structs are never copied to disk. */
typedef struct Record {
    ItemPointerData root;
    uint16 label;
    Route route;
} Record;
typedef struct Builder {
    Relation store;
    Tuplesortstate *sort;
    GraphHeader meta;
    uint64 roots;
    int role;
    Oid vertex;
    HeapGate gate;
    const AttrNumber *extra;
    char tail[48];
} Builder;

static void
check_id(int layout,int64 id)
{
    if((layout!=C32 && layout!=W64) || id<=0 || (layout==C32 && id>PG_UINT32_MAX))
        GUARD_ERROR("ID outside the selected layout");
}

static Address
address(int layout,int64 vid)
{
    uint64 blk;
    Address a;
    check_id(layout,vid);
    /* Constant divisors in the hot path; keep the full 64-bit quotient
     * until the block-space guard below. */
    blk=1+(layout==C32 ? (uint64)vid/C32_SLOTS : (uint64)vid/W64_SLOTS);
    if(blk>MaxBlockNumber) GUARD_ERROR("VID exceeds PostgreSQL block address space");
    a.blk=(BlockNumber)blk;
    a.slot=vid-(blk-1)*SLOTS(layout);
    a.off=GRAPH_HEADER_BYTES+a.slot*layouts[layout].node_width;
    if(a.off+layouts[layout].node_width>NULL_POS) GUARD_ERROR("bad slot offset");
    return a;
}

BlockNumber
node_last(int layout,int64 maxvid)
{
    return maxvid==0 ? 0 : address(layout,maxvid).blk;
}

static Datum
as_json(StringInfo s)
{
    return DirectFunctionCall1(jsonb_in,CStringGetDatum(s->data));
}
PG_FUNCTION_INFO_V1(pgadj_address);
Datum pgadj_address(PG_FUNCTION_ARGS)
{
    int64 vid=PG_GETARG_INT64(0);
    char *name=text_to_cstring(PG_GETARG_TEXT_PP(1));
    int layout=!strcmp(name,"C32") ? C32 : !strcmp(name,"W64") ? W64 : CONTROL;
    Address a=address(layout,vid);
    StringInfoData s;
    initStringInfo(&s);
    appendStringInfo(&s,"{\"block\":%u,\"slot\":%u,\"offset\":%u,\"segment\":%u,"
        "\"in_segment\":%u,\"file_offset\":" UINT64_FORMAT "}",a.blk,a.slot,a.off,
        a.blk/RELSEG_SIZE,a.blk%RELSEG_SIZE,(uint64)(a.blk%RELSEG_SIZE)*BLCKSZ+a.off);
    return as_json(&s);
}

/* Bytes 0..5 TID, 6..7 label, 8..15 optional int8, 16..31 route references. Page tail has
 * one occupancy bit per slot, independent of the TID and of the count. */
static uint64
get_id(const char *p,unsigned k)
{
    uint32 narrow;
    uint64 wide;
    if(k==4){memcpy(&narrow,p,4);return narrow;}
    memcpy(&wide,p,8);
    return wide;
}
static void
put_id(char *p,unsigned k,uint64 id)
{
    uint32 narrow;
    if(k==4){
        if(id>PG_UINT32_MAX) GUARD_ERROR("C32 ID overflow");
        narrow=(uint32)id;
        memcpy(p,&narrow,4);
    }else memcpy(p,&id,8);
}
static void
check_tid(ItemPointer tid)
{
    if(!ItemPointerIsValid(tid) || ItemPointerGetBlockNumber(tid)>MaxBlockNumber ||
       ItemPointerGetOffsetNumber(tid)>MaxHeapTuplesPerPage)
        GUARD_ERROR("invalid root TID");
}
int
adj_cmp(Adj *a,Adj *b)
{
    if(a->td!=b->td) return a->td<b->td ? -1 : 1;
    if(a->neighbor!=b->neighbor) return a->neighbor<b->neighbor ? -1 : 1;
    if(a->eid!=b->eid) return a->eid<b->eid ? -1 : 1;
    return ItemPointerCompare(&a->root,&b->root);
}

bool
node_identity(Page p,const GraphHeader *meta,BlockNumber blk,Oid heap)
{
    GraphHeader *h=header(p);
    PageHeader ph=(PageHeader)p;
    unsigned last;
    uint64 lo,hi;
    if(!blk || !heap || meta->flags<C32 || meta->flags>W64 ||
       meta->marker>PG_INT64_MAX || (uint64)(blk-1)*SLOTS(meta->flags)>meta->marker ||
       PageIsNew(p) || PageGetPageSize(p)!=BLCKSZ || PageGetPageLayoutVersion(p)!=PG_PAGE_LAYOUT_VERSION ||
       ph->pd_lower!=BLCKSZ || ph->pd_upper!=BLCKSZ || ph->pd_special!=BLCKSZ ||
       h->magic!=GRAPH_MAGIC || h->version!=GRAPH_FORMAT || h->stage!=meta->stage || h->vertex_attr!=meta->vertex_attr ||
       h->role!=NODE || h->kind!=NODE_PAGE || h->flags!=meta->flags || h->block!=blk ||
       h->pagesize!=BLCKSZ || h->generation!=meta->generation || h->graph!=meta->graph ||
       h->owner!=heap || meta->nentries!=heap || h->self!=meta->self || h->marker!=meta->marker ||
       h->nentries!=(uint64)(blk-1)*SLOTS(meta->flags) || h->system_id!=meta->system_id ||
       h->db!=meta->db || h->space!=meta->space || h->fileno!=meta->fileno ||
       h->creator_xid!=meta->creator_xid || h->count>SLOTS(meta->flags)) return false;
    /* Slots are numbered low bit first within each byte. Check unused
     * tail bits even on full pages, and count occupancy in two words. */
    last=Min(h->nentries+SLOTS(meta->flags),h->marker+1)-h->nentries;
    lo=g64(p+MAP_POS);
    hi=g64(p+MAP_POS+8);
#ifdef WORDS_BIGENDIAN
    lo=pg_bswap64(lo);
    hi=pg_bswap64(hi);
#endif
    if((blk==1 && (lo&1)) ||
       (last<64 ? (hi || (lo>>last)) : (hi>>(last-64)))) return false;
    return pg_popcount64(lo)+pg_popcount64(hi)==h->count;
}

void
adj_pack(char *q,const GraphHeader *meta,const Adj *e)
{
    unsigned k=layouts[meta->flags].key_width;
    put_id(q,k,e->neighbor);
    put_id(q+k,k,e->eid);
    memcpy(q+2*k,&e->root,6);
    s16(q+2*k+6,e->td);
    /* Only the key lives here. Each container owns its value stripe. */
}

static inline void
unpack_key(const char *q,int layout,unsigned k,uint64 maxvid,Adj *e)
{
    e->td=g16(q+2*k+6);
    memcpy(&e->root,q+2*k,6);
    e->neighbor=get_id(q,k);
    e->eid=get_id(q+k,k);
    check_tid(&e->root);
    check_id(layout,e->neighbor);
    check_id(layout,e->eid);
    if(e->td<2 || e->neighbor>maxvid) GUARD_ERROR("invalid adjacency payload");
}

void
adj_unpack(const char *q,int layout,uint64 maxvid,Adj *e)
{
    unpack_key(q,layout,layouts[layout].key_width,maxvid,e);
    e->prop=PROP_ESCAPE;
}

/* A validated group is contiguous. Specialize the fixed-width decoder
 * once per run, keeping the exact root, VID, EID and sort checks. */
static inline void
unpack_run(const char *q,int layout,unsigned k,uint64 maxvid,
           unsigned td,unsigned n,const char *values,Adj *out)
{
    unsigned i;
    for(i=0;i<n;i++,q+=2*k+8){
        Adj a;
        /* The root and type/direction form one eight-byte key suffix.
         * Decode to locals so validation does not reload partial stores. */
        StaticAssertStmt(offsetof(Adj,td)==offsetof(Adj,root)+6 &&
                         offsetof(Adj,prop)==offsetof(Adj,root)+8, "Adj tail");
        a.neighbor=get_id(q,k);
        a.eid=get_id(q+k,k);
        a.prop=PROP_ESCAPE;
        memcpy((char *)&a+offsetof(Adj,root),q+2*k,8);
        if(values) memcpy(&a.prop,values+8*i,8);
        check_tid(&a.root);
        check_id(layout,a.neighbor);
        check_id(layout,a.eid);
        if(a.td<2 || a.neighbor>maxvid) GUARD_ERROR("invalid adjacency payload");
        out[i]=a;
        if(a.td!=td || (i && out[i-1].neighbor>=a.neighbor && adj_cmp(out+i-1,out+i)>=0))
            GUARD_ERROR("bad adjacency payload or order");
    }
}

void
adj_unpack_group(const char *q,int layout,uint64 maxvid,unsigned td,unsigned n,const char *values,Adj *out)
{
    if(layout==C32) unpack_run(q,C32,4,maxvid,td,n,values,out);
    else if(layout==W64) unpack_run(q,W64,8,maxvid,td,n,values,out);
    else GUARD_ERROR("unknown RXD layout");
}

/* The caller validates td, count and stripe boundaries before entering. */
void
short_group(const char *keys,uint64 maxvid,unsigned td,unsigned n,const char *values,Adj *out)
{
    unsigned i;
    for(i=0;i<n;i++){
        Adj a;
        short_unpack(keys+i*8,td,maxvid,&a);
        if(values) memcpy(&a.prop,values+i*8,8);
        out[i]=a;
        if(i && out[i-1].neighbor>=a.neighbor && adj_cmp(out+i-1,out+i)>=0)
            GUARD_ERROR("bad packed adjacency order");
    }
}

static GraphRef
get_ref(const char *p)
{
    GraphRef r={g32(p),g16(p+4),g16(p+6)};
    if((!r.block && (r.slot || r.gen)) || (r.block && !r.gen))
        GUARD_ERROR("malformed graph reference");
    return r;
}

static void
set_ref(char *p,GraphRef r)
{
    s32(p,r.block);
    s16(p+4,r.slot);
    s16(p+6,r.gen);
}

#include "version.inc"
#include "locator.inc"

static bool
decode(Page p,Address a,int layout,Record *rec,Route *route,Stats *project)
{
    static const char zero[104]={0};
    const GraphLayout *l=&layouts[layout];
    const char *r=(const char *)p+a.off;
    unsigned pos=X1_BYTES,end=l->node_width;
    if(!(((unsigned char *)p)[MAP_POS+a.slot/8] & (1u<<(a.slot%8)))){
        if(memcmp(r,zero,l->node_width)) GUARD_ERROR("nonzero data in empty slot");
        return false;
    }
    memcpy(&rec->root,r,6);
    { ItemPointerData plain=untag(rec->root);check_tid(&plain); }
    memcpy(&rec->label,r+6,2);
    if(!rec->label || (!invalidated(rec->root) && !header(p)->vertex_attr && memcmp(r+8,zero,8))) GUARD_ERROR("invalid label or version reference");
    /* stream_init initializes counters; never read beyond n.
     * Decode into caller storage instead of zeroing and copying 128 B. */
    route->n=0;
    route->xd=get_ref(r+16);
    route->dense=get_ref(r+24);
    if(route->xd.block){
        const char *q=r+X1_BYTES;
        unsigned tag=g16(q);
        if(tag){
            unsigned a=(unsigned char)q[6],b=(unsigned char)q[7];
            if(!(tag&0x4000) || !(tag&0x3fff) || (tag&0x3fff)>MaxHeapAttributeNumber ||
               !g16(q+2) || g16(q+2)>MaxHeapAttributeNumber ||
               !g16(q+4) || g16(q+4)>MaxHeapAttributeNumber ||
               (a<254?a:0)+(b<254?b:0)>32)
                GUARD_ERROR("invalid NODE payload");
        }else if(memcmp(q,zero,INLINE_MAX*l->edge_width))
            GUARD_ERROR("invalid or unsorted Inline entry");
        return true;
    }
    /* Keys grow forward. Matching int8 values grow backwards from
     * the slot end. No additional count or pointer is needed. */
    while(pos+l->edge_width<=end){
        const char *q=r+pos;
        Adj *e=&route->in[route->n];
        if(!memcmp(q,zero,l->edge_width)) break;
        adj_unpack(q,layout,header(p)->marker,e);
        pos+=l->edge_width;
        if(covered(header(p),e->td)){
            if(pos+8>end) GUARD_ERROR("short Inline property");
            end-=8;
            if(project && (!project->filter_type || (e->td>>1)==project->filter_type) &&
               (project->filter_dir==2 || (e->td&1)==project->filter_dir)){
                memcpy(&e->prop,r+end,8);
                project->property_decodes++;
            }
        }
        if(route->n && adj_cmp(e-1,e)>=0)
            GUARD_ERROR("invalid or unsorted Inline entry");
        route->n++;
    }
    if(memcmp(r+pos,zero,end-pos)) GUARD_ERROR("nonzero Inline padding");
    return true;
}

static void
write_slot(Builder *ctx,int64 vid,ItemPointer root,uint16 label,Route *entry,Datum prop,bool prop_null)
{
    int layout=ctx->meta.flags;
    Address a=address(layout,vid);
    const GraphLayout *l=&layouts[layout];
    Record rec;
    GenericXLogState *wal;
    Buffer b;
    Page p;
    char *r;
    bool found;
    if(vid>ctx->meta.marker) GUARD_ERROR("endpoint beyond high water mark");
    wal=GenericXLogStart(ctx->store);
    b=ReadBuffer(ctx->store,a.blk);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=BufferGetPage(b);
    if(!node_identity(p,&ctx->meta,a.blk,ctx->vertex)) GUARD_ERROR("invalid node page during build");
    found=decode(p,a,layout,&rec,&rec.route,NULL);
    if(entry && !found) GUARD_ERROR("edge endpoint is missing");
    if(!entry && found) GUARD_ERROR("duplicate vertex root");
    if(entry && (rec.route.n || rec.route.xd.block || rec.route.dense.block))
        GUARD_ERROR("duplicate relationship publication");
    p=GenericXLogRegisterBuffer(wal,b,0);
    r=(char *)p+a.off;
    if(!entry){
        memcpy(r,root,6);
        memcpy(r+6,&label,2);
        if(ctx->meta.vertex_attr){
            /* The NULL bitmap lives in unused page padding. All 64-bit
             * values including INT64_MIN remain available as payload. */
            if(prop_null)
                ((uint8 *)p)[NULL_POS+a.slot/8]|=1u<<(a.slot%8);
            else {
                int64 value=DatumGetInt64(prop);
                memcpy(r+8,&value,sizeof(value));
            }
        }
        ((unsigned char *)p)[MAP_POS+a.slot/8]|=1u<<(a.slot%8);
        header(p)->count++;
    }else{
        unsigned j,pos=X1_BYTES,end=l->node_width;
        set_ref(r+16,entry->xd);
        set_ref(r+24,entry->dense);
        if(entry->xd.block && ctx->extra){
            if(entry->n) GUARD_ERROR("NODE payload overlaps Inline edges");
            memcpy(r+X1_BYTES,ctx->tail,sizeof(ctx->tail));
        }
        for(j=0;j<entry->n;j++){
            unsigned width=edge_stride(&ctx->meta,entry->in[j].td);
            if(pos+width>end) GUARD_ERROR("Inline tail overflow");
            adj_pack(r+pos,&ctx->meta,&entry->in[j]);
            pos+=l->edge_width;
            if(width>l->edge_width){
                end-=8;
                memcpy(r+end,&entry->in[j].prop,8);
            }
        }
    }
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
}

/* The vertex binding includes these attributes. Only owners with XD have
 * the full 48-byte tail. Fetch the live HOT member before taking the NODE
 * write lock. A NULL is encoded separately from an unrepresentable value. */
static void
encode_tail(Builder *ctx,TupleTableSlot *slot)
{
    char *q=ctx->tail;
    unsigned pos=16;
    bool null;
    int j;
    Datum d;
    memset(q,0,48);
    d=slot_getattr(slot,ctx->extra[0],&null);
    s16(q,0x4000 | (null ? 0x8000 : 0) | ctx->extra[0]);
    if(!null) s64(q+8,DatumGetInt64(d));
    for(j=0;j<2;j++){
        unsigned len;
        struct varlena *v;
        s16(q+2+j*2,ctx->extra[j+1]);
        d=slot_getattr(slot,ctx->extra[j+1],&null);
        if(null){q[6+j]=(char)255;continue;}
        if(toast_raw_datum_size(d)-VARHDRSZ>48-pos){
            q[6+j]=(char)254;
            continue;
        }
        v=PG_DETOAST_DATUM_PACKED(d);
        len=VARSIZE_ANY_EXHDR(v);
        if(len>48-pos) GUARD_ERROR("unexpected NODE text size");
        memcpy(q+pos,VARDATA_ANY(v),len);
        pos+=len;
        q[6+j]=(char)len;
        if((Pointer)v!=DatumGetPointer(d)) pfree(v);
    }
}

static void
prepare_tail(Builder *ctx,uint64 vid)
{
    VertexRoot root;
    Route unused;
    TupleTableSlot *slot;
    ctx->gate.text_root=&root;
    if(!lookup_route(ctx->store,&ctx->meta,&ctx->gate,vid,&unused))
        GUARD_ERROR("absent XD vertex");
    ctx->gate.text_root=NULL;
    slot=fetch_vertex_slot(&ctx->gate,root.tid,vid,root.label);
    encode_tail(ctx,slot);
    ExecClearTuple(slot);
}

static void
publish_route(void *ctx,uint64 vid,Route *route)
{
    Builder *b=ctx;
    if(route->xd.block && b->extra) prepare_tail(b,vid);
    write_slot(b,vid,NULL,0,route,0,false);
}

/* Build exclusively in a fresh, unpublished relation. PostgreSQL abort
 * discards the entire relation even if the second endpoint fails. */
static void
visit_root(Relation index,ItemPointer tid,Datum *v,bool *nulls,bool live,void *arg)
{
    Builder *ctx=arg;
    int i;
    if(!live) return;
    for(i=0;i<(ctx->role==VERTEX_BIND ? 2 : 4);i++)
        if(nulls[i]) GUARD_ERROR("null graph key");
    check_tid(tid);
    if(ctx->role==VERTEX_BIND){
        int label=DatumGetInt32(v[1]);
        if(label<1 || label>65535) GUARD_ERROR("label_id must be 1..65535");
        write_slot(ctx,DatumGetInt64(v[0]),tid,label,NULL,
                   ctx->meta.vertex_attr && !nulls[2] ? v[2] : 0,
                   ctx->meta.vertex_attr && nulls[2]);
    }else{
        int64 src=DatumGetInt64(v[0]),dst=DatumGetInt64(v[1]);
        int64 eid=DatumGetInt64(v[2]);
        int type=DatumGetInt32(v[3]);
        Adj edge;
        check_id(ctx->meta.flags,src);
        check_id(ctx->meta.flags,dst);
        check_id(ctx->meta.flags,eid);
        if(type<1 || type>32767) GUARD_ERROR("type_id must be 1..32767");
        edge=(Adj){dst,eid,*tid,type<<1,PROP_ESCAPE};
        if(covered(&ctx->meta,edge.td) && !nulls[4]) edge.prop=DatumGetInt64(v[4]);
        edge_sort_put(ctx->sort,src,&edge);
        edge.neighbor=src;
        edge.td|=1;
        edge_sort_put(ctx->sort,dst,&edge);
    }
    ctx->roots++;
}

static void
allocate_nodes(Builder *ctx)
{
    Relation r=ctx->store;
    GraphHeader h=ctx->meta;
    BlockNumber blk,last=node_last(h.flags,h.marker);
    if(RelationGetNumberOfBlocks(r)!=1) GUARD_ERROR("refusing to overwrite existing data pages");
    h.kind=NODE_PAGE;
    h.owner=ctx->vertex;
#ifdef PGADJ_TEST
    /* Only the 7 published address vectors. PG itself creates the segment
     * files. No uninitialized block is interpreted as a valid graph page. */
    if(h.marker==13500045 && GetConfigOptionByName("pgadj.sparse_vectors",NULL,true) &&
       !strcmp(GetConfigOptionByName("pgadj.sparse_vectors",NULL,true),"on")){
        BlockNumber points[]={1,2,RELSEG_SIZE-1,RELSEG_SIZE,last};
        PGAlignedBlock zero;
        unsigned i;
        memset(zero.data,0,BLCKSZ);
        LockRelationForExtension(r,ExclusiveLock);
        for(i=0;i<lengthof(points);i++){
            h.block=points[i];
            h.nentries=(uint64)(h.block-1)*SLOTS(h.flags);
            smgrextend(RelationGetSmgr(r),MAIN_FORKNUM,h.block,zero.data,false);
            write_page(r,h.block,&h);
        }
        UnlockRelationForExtension(r,ExclusiveLock);
        return;
    }
#endif
    for(blk=1;blk<=last;blk++){
        CHECK_FOR_INTERRUPTS();
        h.block=blk;
        h.nentries=(uint64)(blk-1)*SLOTS(h.flags);
        write_page(r,P_NEW,&h);
    }
}

double
graph_build_nodes(Relation t,Relation i,IndexInfo *info,Oid node,int64 graph,int64 gen,
                  int role,int layout,Oid vertex,Oid xd,Oid dense,uint64 *roots,const AttrNumber *extra)
{
    Builder ctx={0};
    double scanned;
    Pool sparse,ds;
    ctx.store=open_part(node,NODE,AccessExclusiveLock);
    ctx.meta=check_page(ctx.store,0,graph,gen,NODE,InvalidOid);
    ctx.role=role;
    ctx.vertex=vertex;
    if(ctx.store->rd_createSubid==InvalidSubTransactionId || ctx.meta.flags!=layout ||
       ctx.meta.nentries!=vertex || (role==VERTEX_BIND && RelationGetRelid(t)!=vertex))
        GUARD_ERROR("expected a fresh Node Store bound to this vertex heap");
    if(role==VERTEX_BIND && (info->ii_NumIndexAttrs!=2+(ctx.meta.vertex_attr!=0)+(extra[0]?3:0) ||
       (ctx.meta.vertex_attr && info->ii_IndexAttrNumbers[2]!=ctx.meta.vertex_attr)))
        GUARD_ERROR("vertex include does not match node layout");
    if(role==EDGE_BIND && (info->ii_NumIndexAttrs!=4+(coverage(&ctx.meta)!=0) ||
       (coverage(&ctx.meta) && info->ii_IndexAttrNumbers[4]!=(coverage(&ctx.meta)>>16))))
        GUARD_ERROR("edge include does not match node layout");
    if(role==VERTEX_BIND && extra[0]){
        int j;
        for(j=0;j<3;j++)
            if(info->ii_IndexAttrNumbers[2+(ctx.meta.vertex_attr!=0)+j]!=extra[j] ||
               TupleDescAttr(RelationGetDescr(t),extra[j]-1)->attgenerated=='v')
                GUARD_ERROR("unexpected NODE payload binding");
    }
    if(role==EDGE_BIND && extra[0]){
        ctx.extra=extra;
        ctx.gate.heap=table_open(vertex,AccessShareLock);
        ctx.gate.blocks=RelationGetNumberOfBlocks(ctx.gate.heap);
    }
    if(role==VERTEX_BIND) allocate_nodes(&ctx);
    else{
        pool_open(&sparse,xd,RXD,&ctx.meta,true);
        pool_open(&ds,dense,DENSE,&ctx.meta,true);
        ctx.sort=tuplesort_begin_datum(BYTEAOID,ByteaLessOperator,InvalidOid,false,
                                        work_mem,NULL,TUPLESORT_NONE);
    }
    scanned=table_index_build_scan(t,i,info,true,true,visit_root,&ctx,NULL);
    if(ctx.sort){
        edge_sort_finish(ctx.sort,&sparse,&ds,publish_route,&ctx,ctx.roots);
        relation_close(ds.r,NoLock);
        relation_close(sparse.r,NoLock);
    }
    if(ctx.gate.vscan){
        ExecDropSingleTupleTableSlot(ctx.gate.vslot);
        table_index_fetch_end(ctx.gate.vscan);
    }
    if(ctx.gate.heap) table_close(ctx.gate.heap,NoLock);
    relation_close(ctx.store,NoLock);
    *roots=ctx.roots;
    return scanned;
}

/* Visibility belongs to the heap. Copy the root because HOT can change it.
 * No heap access, tuple deformation, or JSON conversion under a page lock. */
static ItemPointerData
visible_root(Relation heap,ItemPointerData root,Record *rec,int64 vid,Adj *edge)
{
    struct IndexFetchTableData *scan;
    TupleTableSlot *slot;
    ItemPointerData visible;
    bool again=false,dead=false;
    const char *cols[]={"vid","label_id","src","dst","eid","type_id"};
    int64 expected[6]={vid,rec->label,0,0,0,0};
    int j;
    if(edge){
        expected[2]=(edge->td&1) ? edge->neighbor : vid;
        expected[3]=(edge->td&1) ? vid : edge->neighbor;
        expected[4]=edge->eid;
        expected[5]=edge->td>>1;
    }
    if(ItemPointerGetBlockNumber(&root)>=RelationGetNumberOfBlocks(heap))
        GUARD_ERROR("root outside heap");
    scan=table_index_fetch_begin(heap);
    slot=table_slot_create(heap,NULL);
    if(!table_index_fetch_tuple(scan,&root,GetActiveSnapshot(),slot,&again,&dead) || again || dead)
        GUARD_ERROR("frozen graph root is not uniquely visible");
    visible=slot->tts_tid;
    for(j=edge ? 2 : 0;j<(edge ? 6 : 2);j++){
        bool null;
        AttrNumber a=get_attnum(RelationGetRelid(heap),cols[j]);
        Datum d;
        if(a<=0 || TupleDescAttr(RelationGetDescr(heap),a-1)->atttypid!=
           ((j==1 || j==5) ? INT4OID : INT8OID)) GUARD_ERROR("unexpected heap key type");
        d=slot_getattr(slot,a,&null);
        if(null || (j==1 || j==5 ? DatumGetInt32(d) : DatumGetInt64(d))!=expected[j])
            GUARD_ERROR("root points to a different heap key");
    }
    ExecDropSingleTupleTableSlot(slot);
    table_index_fetch_end(scan);
    return visible;
}

static void
append_tids(StringInfo s,ItemPointer root,ItemPointer visible)
{
    appendStringInfo(s,",\"root_tid\":\"(%u,%u)\",\"visible_tid\":\"(%u,%u)\"",
                     ItemPointerGetBlockNumber(root),ItemPointerGetOffsetNumber(root),
                     ItemPointerGetBlockNumber(visible),ItemPointerGetOffsetNumber(visible));
}

PG_FUNCTION_INFO_V1(pgadj_read_node);
Datum pgadj_read_node(PG_FUNCTION_ARGS)
{
    Oid vertex=PG_GETARG_OID(3),edge=PG_GETARG_OID(4);
    int layout=PG_GETARG_INT32(5);
    int64 vid=PG_GETARG_INT64(6);
    Relation r,v,e;
    Pool sparse,ds;
    int type=PG_GETARG_INT32(10),dir=PG_GETARG_INT32(11);
    Adj *edges;
    unsigned n;
    Address a;
    GraphHeader meta;
    Buffer b;
    Record rec;
    bool found,dirty;
    unsigned retained=0;
    ItemPointerData visible;
    unsigned i;
    StringInfoData s;
    admin_only();
    a=address(layout,vid);
    r=open_part(PG_GETARG_OID(0),NODE,AccessShareLock);
    meta=check_page(r,0,PG_GETARG_INT64(1),PG_GETARG_INT64(2),NODE,InvalidOid);
    if(meta.flags!=layout || meta.nentries!=vertex || meta.marker!=PG_GETARG_INT64(7) ||
       RelationGetNumberOfBlocks(r)!=1+node_last(layout,meta.marker))
        GUARD_ERROR("wrong node binding or truncated store");
    if(type<0 || type>32767 || dir<0 || dir>2) GUARD_ERROR("invalid group filter");
    pool_open(&sparse,PG_GETARG_OID(8),RXD,&meta,false);
    pool_open(&ds,PG_GETARG_OID(9),DENSE,&meta,false);
    if(vid>meta.marker){
        relation_close(ds.r,NoLock);
        relation_close(sparse.r,NoLock);
        relation_close(r,NoLock);
        PG_RETURN_NULL();
    }
    b=ReadBuffer(r,a.blk);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    if(!node_identity(BufferGetPage(b),&meta,a.blk,vertex))
        GUARD_ERROR("node identity, format or occupancy mismatch");
    {
        PGAlignedBlock scratch;
        found=decode(k_view(b,a,vid,&scratch),a,layout,&rec,&rec.route,NULL);
    }
    UnlockReleaseBuffer(b);
    dirty=found && invalidated(rec.root);
    if(dirty){
        Relation heap=table_open(vertex,AccessShareLock);
        HeapGate gate={.heap=heap,.blocks=RelationGetNumberOfBlocks(heap),.node=r};
        retained=(rec.root.ip_posid&KEEP_FIELDS)>>11;
        rec.root=resolve_candidate(&gate,rec.root,vid,rec.label);
        locator_close(&gate);
        table_close(heap,NoLock);
    }
    relation_close(r,NoLock);
    if(found) edges=route_read(&sparse,&ds,vid,&rec.route,type,dir,&n);
    relation_close(ds.r,NoLock);
    relation_close(sparse.r,NoLock);
    if(!found) PG_RETURN_NULL();

    v=table_open(vertex,AccessShareLock);
    e=table_open(edge,AccessShareLock);
    if(v->rd_rel->relam!=HEAP_TABLE_AM_OID || e->rd_rel->relam!=HEAP_TABLE_AM_OID)
        GUARD_ERROR("expected heap tables");
    visible=visible_root(v,rec.root,&rec,vid,NULL);
    initStringInfo(&s);
    appendStringInfo(&s,"{\"vid\":" INT64_FORMAT ",\"block\":%u,\"slot\":%u,\"offset\":%u,\"label_id\":%u",
                     vid,a.blk,a.slot,a.off,rec.label);
    append_tids(&s,&rec.root,&visible);
    appendStringInfo(&s,",\"cover_invalid\":%s,\"retained_mask\":%u",
                     dirty?"true":"false",retained);
    appendStringInfo(&s,",\"rxd\":[%u,%u,%u],\"dense\":[%u,%u,%u],"
                     "\"slot_bytes\":%u,\"used\":%u,\"groups\":%u,\"dense_groups\":%u,\"edges\":[",
                     rec.route.xd.block,rec.route.xd.slot,rec.route.xd.gen,
                     rec.route.dense.block,rec.route.dense.slot,rec.route.dense.gen,
                     rec.route.width,rec.route.used,rec.route.groups,rec.route.dirs);
    for(i=0;i<n;i++){
        Adj *d=&edges[i];
        visible=visible_root(e,d->root,&rec,vid,d);
        appendStringInfo(&s,"%s{\"neighbor\":" UINT64_FORMAT ",\"eid\":" UINT64_FORMAT
                         ",\"type_id\":%u,\"dir\":\"%s\"",i ? "," : "",
                         d->neighbor,d->eid,d->td>>1,d->td&1 ? "IN" : "OUT");
        append_tids(&s,&d->root,&visible);
        appendStringInfoChar(&s,'}');
    }
    appendStringInfoString(&s,"]}");
    table_close(e,NoLock);
    table_close(v,NoLock);
    return as_json(&s);
}

#ifdef PGADJ_TEST
/* Only in a newly built, disposable generation inside a test transaction. */
PG_FUNCTION_INFO_V1(pgadj_test_fault);
Datum pgadj_test_fault(PG_FUNCTION_ARGS)
{
    Relation r;
    Buffer b;
    GenericXLogState *wal;
    Page p;
    GraphHeader *h;
    int fault=PG_GETARG_INT32(1);
    admin_only();
    r=open_part(PG_GETARG_OID(0),NODE,AccessExclusiveLock);
    if(r->rd_createSubid==InvalidSubTransactionId || RelationGetNumberOfBlocks(r)<2)
        GUARD_ERROR("faults require an unpublished fixture");
    if(fault==10){
        RelationTruncate(r,1);
    }else{
        b=ReadBuffer(r,1);
        LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
        wal=GenericXLogStart(r);
        p=GenericXLogRegisterBuffer(wal,b,0);
        h=header(p);
        if(h->flags!=C32 || h->kind!=NODE_PAGE) GUARD_ERROR("wrong fault fixture");
        switch(fault){
            case 1: h->version=0; break;
            case 2: h->generation++; break;
            case 3: h->role=RXD; break;
            case 4: h->owner++; break;
            case 5: h->block++; break;
            case 6: h->count=101; break;
            case 7: h->flags=W64; break;
            case 8: memset((char *)p+128+80,0,80); break;
            case 9: ((PageHeader)p)->pd_lower=128; break;
            case 11: memcpy((char *)p+128+80,(char *)p+128+160,6); break;
            case 12: ((char *)p)[128+80+16]=1; break;
            case 13: ((unsigned char *)p)[BLCKSZ-1]|=128; h->count++; break;
            default: GUARD_ERROR("unexpected test fault");
        }
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(b);
    }
    relation_close(r,NoLock);
    PG_RETURN_VOID();
}
#endif

PG_FUNCTION_INFO_V1(pgadj_check_span);
Datum pgadj_check_span(PG_FUNCTION_ARGS)
{
    int layout=PG_GETARG_INT32(0);
    int64 maxvid=PG_GETARG_INT64(1), n=PG_GETARG_INT64(2);
    admin_only();
    if(n==0 && maxvid==0) PG_RETURN_VOID();
    (void)address(layout,maxvid);
#ifdef PGADJ_TEST
    if(maxvid==13500045 && GetConfigOptionByName("pgadj.sparse_vectors",NULL,true) &&
       !strcmp(GetConfigOptionByName("pgadj.sparse_vectors",NULL,true),"on"))
        PG_RETURN_VOID();
#endif
    if(n<1 || (uint64)maxvid>65536+4*(uint64)n)
        GUARD_ERROR("VID span too sparse; remap the internal IDs");
    PG_RETURN_VOID();
}

void
vertex_keys(HeapGate *gate)
{
    if(!gate->vid_att){
        Relation h=gate->heap;
        gate->vid_att=get_attnum(RelationGetRelid(h),"vid");
        gate->label_att=get_attnum(RelationGetRelid(h),"label_id");
        if(gate->vid_att<=0 || gate->label_att<=0 ||
           TupleDescAttr(RelationGetDescr(h),gate->vid_att-1)->atttypid!=INT8OID ||
           TupleDescAttr(RelationGetDescr(h),gate->label_att-1)->atttypid!=INT4OID)
            GUARD_ERROR("unexpected vertex key type");
    }
}

/* The TID is a root, not necessarily the tuple visible to the caller.
 * Reuse the table AM handle and slot, never reuse a row or VM decision.
 * Reset the AM before each independent lookup, even on the same block. */
TupleTableSlot *
fetch_vertex_slot(HeapGate *gate,ItemPointerData root,uint64 vid,uint16 label)
{
    (void)resolve_candidate(gate,root,vid,label);
    return gate->vslot;
}

static void
fetch_vertex(HeapGate *gate,ItemPointerData root,uint64 vid,uint16 label,VertexValue *dst)
{
    (void)fetch_vertex_slot(gate,root,vid,label);
    if(gate->project_att){
        Datum v=slot_getattr(gate->vslot,gate->project_att,&dst->isnull);
        dst->value=dst->isnull ? 0 : DatumGetInt64(v);
    }
    ExecClearTuple(gate->vslot);
}

/* Remove only attribute numbers from the copied descriptor. Never
 * change byte lengths: the second text starts after the first even
 * when the first has expired. Zero is not a valid user attribute. */
static inline void
copy_tail(const char *src,VertexRoot *dst,bool xd)
{
    unsigned flags=dst->tid.ip_posid;
    char *q=dst->tail;
    if(!xd || (invalidated(dst->tid) && !(flags&KEEP_TAIL))){
        s16(q,0);
        return;
    }
    memcpy(q,src,48);
    if(invalidated(dst->tid)){
        if(!(flags&KEEP_NUMBER)) s16(q,g16(q)&0xc000);
        if(!(flags&KEEP_FIRST)) s16(q+2,0);
        if(!(flags&KEEP_SECOND)) s16(q+4,0);
    }
}

/* A clean scalar needs a VM proof. A dirty one needs a certificate. */
static inline void
copy_hot(Page p,Address a,ItemPointerData root,VertexValue *dst)
{
    if(invalidated(root) && !(root.ip_posid&KEEP_SCALAR)) return;
    dst->isnull=(((uint8 *)p)[NULL_POS+a.slot/8] & (1u<<(a.slot%8)))!=0;
    if(invalidated(root)) dst->value=packed_scalar(p+a.off+8);
    else memcpy(&dst->value,(char *)p+a.off+8,8);
    if(dst->isnull && dst->value!=0) GUARD_ERROR("malformed null vertex value");
}

static inline void
visit_vertex(HeapGate *gate,ItemPointerData root,uint64 id,uint16 label,VertexValue *dst)
{
    if(invalidated(root)){
        /* Existence/label/adjacency come from the snapshot topology.
         * A topology-only walk never follows a property history link. */
        if(gate->project_att){
            if(gate->inline_prop && gate->enabled && (root.ip_posid&KEEP_SCALAR)){
                gate->inline_hits++;
                return;
            }
            gate->fetches++;
            fetch_vertex(gate,root,id,label,dst);
        }
        return;
    }
    if(gate->project_att && !gate->inline_prop){
        if(ItemPointerGetBlockNumber(&root)>=gate->blocks) GUARD_ERROR("root outside heap");
        gate->fetches++;
    }else if(visible_block(gate,&gate->vertex_map,ItemPointerGetBlockNumber(&root))){
        if(gate->inline_prop) gate->inline_hits++;
        return;
    }
    fetch_vertex(gate,root,id,label,dst);
}

/* Fetch a vertex root and its routing fields, validating the same snapshot
 * as the edge cursor. No data-page pin is held across the heap access. */
bool
lookup_route(Relation node,GraphHeader *meta,HeapGate *gate,int64 vid,Route *route)
{
    PGAlignedBlock scratch;
    Page view;
    Relation vertex=gate->heap;
    Address a=address(meta->flags,vid);
    Buffer b;
    Record rec;
    bool found;
    if(vid>meta->marker) return false;
    b=ReadBuffer(node,a.blk);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    if(!node_identity(BufferGetPage(b),meta,a.blk,RelationGetRelid(vertex)))
        GUARD_ERROR("node identity, format or occupancy mismatch");
    view=k_view(b,a,vid,&scratch);
    found=decode(view,a,meta->flags,&rec,route,gate->projection);
    if(found && gate->text_root){
        VertexRoot *dst=gate->text_root;
        dst->tid=rec.root;
        dst->label=rec.label;
        copy_tail(view+a.off+X1_BYTES,dst,route->xd.block!=0);
    }
    if(found && gate->inline_prop) copy_hot(view,a,rec.root,&gate->current);
    UnlockReleaseBuffer(b);
    if(!found) return false;
    if(!gate->text_root)
        visit_vertex(gate,rec.root,vid,rec.label,&gate->current);
    return true;
}

/* Consume the maximal prefix on one physical page. Callers have already
 * sorted and deduplicated input keys. Decode under the buffer lock and
 * perform visibility checks only after releasing the pin. */
int
lookup_sorted_routes(Relation node,GraphHeader *meta,HeapGate *gate,
                     const uint64 *ids,int n,Route *routes)
{
    struct {ItemPointerData root;uint16 label;} keys[100];
    PGAlignedBlock scratch;
    Address first=address(meta->flags,ids[0]);
    Buffer buf=ReadBuffer(node,first.blk);
    Page page;
    int count=0;
    LockBuffer(buf,BUFFER_LOCK_SHARE);
    page=BufferGetPage(buf);
    if(!node_identity(page,meta,first.blk,RelationGetRelid(gate->heap)))
        GUARD_ERROR("NODE identity mismatch in sorted expansion");
    while(count<n && count<lengthof(keys)){
        Address a=address(meta->flags,ids[count]);
        Record rec;
        if(a.blk!=first.blk) break;
        if(ids[count]>meta->marker || !decode(k_view(buf,a,ids[count],&scratch),a,meta->flags,&rec,routes+count,NULL))
            GUARD_ERROR("missing vertex in sorted expansion");
        keys[count].root=rec.root;
        keys[count].label=rec.label;
        count++;
    }
    UnlockReleaseBuffer(buf);
    for(int i=0;i<count;i++)
        visit_vertex(gate,keys[i].root,ids[i],keys[i].label,&gate->current);
    return count;
}

/* Batch one BFS frontier by NODE block, never by vertex heap block.
 * The caller's FIFO is immutable. The linked buckets contain queue indexes
 * plus one. They are reset only for touched blocks. Every slot still gets
 * the full integrity checks and its own heap visibility decision. */
bool
read_frontier(Relation node,GraphHeader *meta,HeapGate *gate,
                   const uint64 *ids,unsigned n,Size budget,Stats *stats,bool expand)
{
    const unsigned cap=Min(n,8192U);
    const unsigned slots=SLOTS(meta->flags);
    const unsigned blocks=meta->marker/slots+1;
    const Size bytes=((Size)blocks+2*cap)*sizeof(uint32);
    const Size per_row=(expand ? sizeof(Route) : 0) +
                        (gate->project_att ? sizeof(VertexValue) : 0) +
                        (gate->text_root ? sizeof(VertexRoot) : 0);
    uint32 *heads,*links,*touched;
    unsigned base;
    if(n<32 || bytes>budget || blocks>cap*32U) return false;
    /* Wide nonterminal layers amortize a shared lock and the page
     * validation over many vertices. Retain only decoded routes, with
     * no page pointers. The queue and every route stay in FIFO order.
     * Never allocate the vector when the caller needs scalar fallback. */
    if(expand && (n<256 || blocks>n)) return false;
    if(per_row && n>(budget-bytes)/per_row) return false;
    if(expand) gate->layer_routes=palloc(n*sizeof(Route));
    if(gate->project_att) gate->layer_values=palloc(n*sizeof(VertexValue));
    if(gate->text_root) gate->layer_roots=palloc(n*sizeof(VertexRoot));
    heads=palloc0(bytes);
    links=heads+blocks;
    touched=links+cap;
    for(base=0;base<n;base+=cap){
        unsigned i,k,nt=0;
        const uint64 *batch=ids+base;
        for(i=0;i<Min(n-base,cap);i++){
            uint64 id=batch[i];
            unsigned bucket;
            if(!id || id>meta->marker) GUARD_ERROR("invalid terminal VID");
            bucket=id/slots;
            if(!heads[bucket]) touched[nt++]=bucket;
            links[i]=heads[bucket];
            heads[bucket]=i+1;
        }
        for(k=0;k<nt;k++){
            const uint32 bucket=touched[k];
            BlockNumber blk=bucket+1;
            Buffer b;
            Page p;
            Record rec;
            struct { ItemPointerData root; uint16 label; uint64 id; uint32 pos; } keys[100];
            unsigned j,count=0;
            CHECK_FOR_INTERRUPTS();
            b=ReadBuffer(node,blk);
            LockBuffer(b,BUFFER_LOCK_SHARE);
            p=BufferGetPage(b);
            if(!node_identity(p,meta,blk,RelationGetRelid(gate->heap)))
                GUARD_ERROR("node identity, format or occupancy mismatch");
            for(j=heads[bucket];j;j=links[j-1]){
                uint64 id=batch[j-1];
                unsigned slot=id-(uint64)bucket*slots;
                Address a={blk,slot,GRAPH_HEADER_BYTES+slot*layouts[meta->flags].node_width};
                PGAlignedBlock scratch;
                Page view=k_view(b,a,id,&scratch);
                Route *dest=expand ? &gate->layer_routes[base+j-1] : &rec.route;
                if(count>=lengthof(keys) || !decode(view,a,meta->flags,&rec,dest,expand ? gate->projection : NULL))
                    GUARD_ERROR("missing BFS endpoint");
                keys[count].root=rec.root;
                keys[count].label=rec.label;
                keys[count].pos=base+j-1;
                if(gate->layer_roots){
                    VertexRoot *dstrow=&gate->layer_roots[base+j-1];
                    dstrow->tid=rec.root;
                    dstrow->label=rec.label;
                    copy_tail(view+a.off+X1_BYTES,dstrow,dest->xd.block!=0);
                }
                if(gate->inline_prop) copy_hot(view,a,rec.root,&gate->layer_values[keys[count].pos]);
                keys[count++].id=id;
            }
            UnlockReleaseBuffer(b);
            heads[bucket]=0;
            if(expand){
                stats->route_pages++;
                stats->route_rows+=count;
            }else{
                stats->terminal_pages++;
                stats->terminal_rows+=count;
            }
            /* Deferred text projection validates every root against the
             * snapshot before exposing the layer, including VM hits. */
            if(gate->layer_roots) continue;
            for(j=0;j<count;j++){
                visit_vertex(gate,keys[j].root,keys[j].id,keys[j].label,
                             gate->layer_values ? &gate->layer_values[keys[j].pos] : NULL);
            }
        }
    }
    pfree(heads);
    return true;
}

#include "refresh.inc"
#include "mutation.inc"
