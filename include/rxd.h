#ifndef PGADJ_RXD_H
#define PGADJ_RXD_H
#include "graph.h"
#include "access/htup_details.h"
#include "access/visibilitymap.h"
#include "storage/buffile.h"
#include "utils/tuplesort.h"

/* No slot page has more than 63 slots. In a frozen, never recycled
 * direct leaf, gen carries type_dir. The page validates owner/generation. */
#define DIRECT_SLOT 0xffffU
#define XD_CLASSES 11
/* Logical 2 KiB for topology, at most 8 bytes per property-bearing key. */
#define XD_SLOT_MAX 3072
#define XD_BUDGET 2048
#define XD_DIR_MAX ((XD_BUDGET-16)/24)
#define LEAF_CAP(l) ((BLCKSZ-GRAPH_HEADER_BYTES)/layouts[l].edge_width)

typedef struct Adj {
    uint64 neighbor,eid;
    ItemPointerData root;
    uint16 td;
    /* All int8 values are legal. The escape asks the reader to fetch the
     * heap value, so a true INT64_MIN and a SQL NULL remain distinct. */
    int64 prop;
} Adj;
#define PROP_ESCAPE PG_INT64_MIN
#define GROUP_CAP(h,td) ((BLCKSZ-GRAPH_HEADER_BYTES)/edge_stride((h),(td)))
typedef struct GraphRef {
    uint32 block;
    uint16 slot,gen;
} GraphRef;
StaticAssertDecl(sizeof(GraphRef)==8 && offsetof(GraphRef,gen)==6,"GraphRef format");
/* Per-write scratch only. No reference to this batch is stored on disk. */
#define RXD_RETIRE_MAX 32
typedef struct RxdRetireBatch {
    unsigned n;
    BlockNumber blocks[RXD_RETIRE_MAX];
    uint16 widths[RXD_RETIRE_MAX],cells[RXD_RETIRE_MAX];
} RxdRetireBatch;
typedef struct Pool {
    Relation r;
    GraphHeader meta;
    BlockNumber hints[XD_CLASSES];
    bool missed[XD_CLASSES];
    bool live;
    RxdRetireBatch *retire;
} Pool;
typedef struct Route {
    GraphRef xd,dense;
    uint16 width,used,groups,dirs;
    unsigned n;
    Adj in[3];
} Route;

static inline unsigned g16(const char *p){uint16 x;memcpy(&x,p,2);return x;}
static inline uint32 g32(const char *p){uint32 x;memcpy(&x,p,4);return x;}
static inline uint64 g64(const char *p){uint64 x;memcpy(&x,p,8);return x;}
static inline void s16(char *p,uint16 x){memcpy(p,&x,2);}
static inline void s32(char *p,uint32 x){memcpy(p,&x,4);}
static inline void s64(char *p,uint64 x){memcpy(p,&x,8);}
/* Covered groups can store VID:16, EID:24, block:15, offset:9 in
 * one word. Type/direction belongs to the group. No ID is remapped.
 * Any non-representable member forces full keys for that whole group. */
#define SHORT_LEAF 0x80000000U
#define SHORT_CAP ((BLCKSZ-GRAPH_HEADER_BYTES)/16)
StaticAssertDecl(MaxHeapTuplesPerPage<=511,"nine-bit heap offsets");
static inline bool short_key_ok(const Adj *a){
    return a->neighbor<=65535 && a->eid<=0xffffff &&
           ItemPointerGetBlockNumber(&a->root)<=32767;
}
static inline void short_pack(char *p,const Adj *a){
    if(!short_key_ok(a)) GUARD_ERROR("lossy short key");
    /* Numeric order is exactly (neighbor, eid, block, offset). */
    s64(p,(a->neighbor<<48) | (a->eid<<24) |
        ((uint64)ItemPointerGetBlockNumber(&a->root)<<9) |
        ItemPointerGetOffsetNumber(&a->root));
}
static inline void short_unpack(const char *p,unsigned td,uint64 maxvid,Adj *a){
    uint64 v=g64(p);
    unsigned off=v&511;
    a->neighbor=v>>48;
    a->eid=(v>>24)&0xffffff;
    a->td=td;
    a->prop=PROP_ESCAPE;
    ItemPointerSet(&a->root,(v>>9)&32767,off);
    if(!a->neighbor || a->neighbor>maxvid || !a->eid || !off || off>MaxHeapTuplesPerPage)
        GUARD_ERROR("invalid short adjacency");
}
extern int adj_cmp(Adj *,Adj *);
extern void adj_pack(char *,const GraphHeader *,const Adj *);
extern void adj_unpack(const char *,int,uint64,Adj *);
extern unsigned pool_width(unsigned used);
extern void pool_open(Pool *,Oid,int,GraphHeader *,bool);
extern bool pool_identity(Page,const GraphHeader *,BlockNumber);
extern void pool_retire(Pool *,GraphRef,uint64);
extern void pool_unlink(Pool *,GraphRef,GraphRef,uint64);
extern void rxd_flush_retired(Pool *);
extern void queue_aux(Pool *,int,unsigned,BlockNumber,unsigned);
extern BlockNumber take_aux(Pool *,int,unsigned,unsigned *);
extern void pool_reserve_begin(Pool *);
extern void pool_reserve_end(Pool *);
extern GraphRef pool_write(Pool *,const char *,unsigned);
/* The returned RXD cell is valid only under the caller's shared buffer lock. */
extern const char *pool_slot(Pool *,GraphRef,uint64,Buffer *,unsigned *);
extern void adj_unpack_group(const char *,int,uint64,unsigned,unsigned,const char *,Adj *);
extern void short_group(const char *,uint64,unsigned,unsigned,const char *,Adj *);
#define DIR_CAP ((BLCKSZ-GRAPH_HEADER_BYTES)/24)
#define ROOT_CAP ((BLCKSZ-GRAPH_HEADER_BYTES)/8)
#define BRANCH_CAP(l) ((BLCKSZ-GRAPH_HEADER_BYTES)/(layouts[l].edge_width+8))
#define SMALL_RUN 512
typedef struct Run {
    Adj *rows;
    BufFile *file;
    uint64 count,pos;
} Run;
typedef struct DenseGroup {
    uint32 td,root,first,last;
    uint64 count;
} DenseGroup;
typedef struct Stats {
    uint64 node_visits,xd_visits,dense_visits;
    uint64 directories,branches,leaves,checks,probes,rows,terminal_pages,terminal_rows;
    uint64 property_decodes,packed_keys,route_pages,route_rows;
    uint64 direct_keys,text_rows,heap_batches,heap_groups,heap_batch_rows;
    uint64 candidate_count,final_depth;
    uint64 reverse_probes,reverse_edges,reverse_hits,meet_frontier,meet_remaining;
    bool meet_used;
    uint64 direct_rows,decision_rows,decision_pages,sparse_chunks;
    bool project,key_batches;
    int filter_type,filter_dir;
} Stats;
typedef struct DenseCursor {
    DenseGroup group;
    /* For immutable path copies, leaf order belongs to the new root. */
    BlockNumber parent[8];
    unsigned pos_in_parent[8],nchild[8],depth;
    BlockNumber next;
    unsigned pos,n;
    uint64 seen,goal;
    /* Scalar iteration and direct-key BFS are mutually exclusive.
     * A page pointer never survives UnlockReleaseBuffer. */
    union {
        Adj page[504];
        uint64 words[SHORT_CAP];
    };
    Adj prev;
    bool has_prev;
} DenseCursor;
typedef struct Stream {
    Pool *ds;
    uint64 vid,goal;
    DenseGroup *groups;
    unsigned ng,di,ns,si;
    Adj sparse[128];
    DenseCursor cursor;
    Stats *stats;
    bool started,direct_leaf,preloaded;
    DenseGroup local[2];
    unsigned nruns,run_index,raw_start,raw_td;
    struct {unsigned td,first,n;} runs[2];
} Stream;
extern int dense_layout;
extern void dense_pair(Pool *,uint64,unsigned,Run *,unsigned,unsigned,bool,DenseGroup *);
extern void dense_local(Stream *,BlockNumber,unsigned,int,bool);
extern Buffer pool_get(Pool *,BlockNumber,int);
extern BlockNumber pool_add(Pool *,int,unsigned,unsigned,uint64);
extern void run_take(Run *,Adj *,unsigned);
extern DenseGroup dense_build(Pool *,uint64,unsigned,Run *,uint64,int,bool);
extern GraphRef directory_write(Pool *,uint64,DenseGroup *,unsigned);
extern DenseGroup *directory_read(Pool *,uint64,GraphRef,int,unsigned *,Stats *);
extern void dense_unlink_tree(Pool *,uint64,GraphRef);
extern bool dense_edit(Pool *,uint64,Route *,Adj *,unsigned,int,int64 *);
extern unsigned dense_verify(Pool *,uint64,DenseGroup *);
extern void stream_init(Stream *,Pool *,Pool *,uint64,Route *,int,int,Stats *);
extern void stream_rewind(Stream *,uint64);
extern unsigned stream_batch(Stream *,const Adj **);
extern bool stream_next(Stream *,Adj *);
extern void stream_free(Stream *);
extern Adj *route_read(Pool *,Pool *,uint64,Route *,int,int,unsigned *);
extern void edge_sort_put(Tuplesortstate *,uint64,Adj *);
typedef void (*PublishRoute)(void *,uint64,Route *);
extern void pack_owner(Pool *,Pool *,uint64,Adj *,unsigned,PublishRoute,void *);
extern void edge_sort_finish(Tuplesortstate *,Pool *,Pool *,PublishRoute,void *,uint64);
/* One visibility-map buffer per heap and per reader. Never cache a VM
 * bit across tuples, statements, graph generations or relations. */
typedef struct VertexValue {
    int64 value;
    bool isnull;
} VertexValue;
#define VM_PER_BYTE (BITS_PER_BYTE/BITS_PER_HEAPBLOCK)
#define VM_COVERAGE ((BLCKSZ-MAXALIGN(SizeOfPageHeaderData))*VM_PER_BYTE)
StaticAssertDecl(BITS_PER_HEAPBLOCK==2 && VM_PER_BYTE==4,"PG18 visibility map");
typedef struct LiveMap {
    const volatile uint8 *bytes;
    BlockNumber base;
} LiveMap;

/* Temporary projection state. No on-disk format or NODE width change. */
typedef struct VertexRoot {
    ItemPointerData tid;
    uint16 label;
    /* Self-describing, copied by value; first word zero signals a miss. */
    char tail[48];
} VertexRoot;

/* Non-HOT publication. Bits 11..14 explicitly certify fields unchanged
 * since the last safe cover. A new entity never inherits a certificate.
 * No flag is passed to the table AM. */
#define PGADJ_DIRTY  0x8000U
#define KEEP_SCALAR  0x0800U
#define KEEP_NUMBER  0x1000U
#define KEEP_FIRST   0x2000U
#define KEEP_SECOND  0x4000U
#define KEEP_TAIL    (KEEP_NUMBER|KEEP_FIRST|KEEP_SECOND)
#define KEEP_FIELDS  (KEEP_SCALAR|KEEP_TAIL)
#define ROOT_OFFSET  0x07ffU
StaticAssertDecl(MaxHeapTuplesPerPage<=ROOT_OFFSET,"insufficient spare TID bits");
static inline bool invalidated(ItemPointerData t) {return (t.ip_posid & PGADJ_DIRTY)!=0;}
typedef struct HeapGate {
    Relation node;
    Oid vi;
    Relation heap;
    BlockNumber blocks;
    Buffer vm;
    uint64 hits,fetches;
    bool enabled;
    Stats *projection;
    /* Statement-local. Only allocated on the first vertex heap visit. */
    MemoryContext fetch_owner;
    struct IndexFetchTableData *vscan;
    TupleTableSlot *vslot;
    AttrNumber vid_att,label_att;
    uint64 fetch_inits,inline_hits;
    AttrNumber project_att;
    bool inline_prop;
    VertexValue current,*layer_values;
    Route *layer_routes;
    VertexRoot *text_root,*layer_roots;
    LiveMap vertex_map;
} HeapGate;
extern bool graph_vm_block(HeapGate *,BlockNumber);
/* A LiveMap borrows a single private pin from its gate. Each access
 * rereads a volatile byte. When the block leaves this range, drop the
 * pointer before PG repins. The generation is immutable and open_reader
 * excludes SERIALIZABLE, so PredicateLockPage is a no-op here. */
static inline bool
visible_block(HeapGate *g,LiveMap *map,BlockNumber blk)
{
    uint32 rel=blk-map->base;
    if(unlikely(blk>=g->blocks)) GUARD_ERROR("root outside heap");
    if(likely(map->bytes!=NULL && rel<VM_COVERAGE)){
        unsigned off=(rel%VM_PER_BYTE)*BITS_PER_HEAPBLOCK;
        if(likely(map->bytes[rel/VM_PER_BYTE] & (VISIBILITYMAP_ALL_VISIBLE<<off))){
            g->hits++;
            return true;
        }
        g->fetches++;
        return false;
    }else{
        bool hit;
        map->bytes=NULL;
        hit=graph_vm_block(g,blk);
        if(BufferIsValid(g->vm)){
            map->base=(blk/VM_COVERAGE)*VM_COVERAGE;
            map->bytes=(const volatile uint8 *)PageGetContents(BufferGetPage(g->vm));
        }
        return hit;
    }
}


extern void vertex_keys(HeapGate *);
extern TupleTableSlot *fetch_vertex_slot(HeapGate *,ItemPointerData,uint64,uint16);
extern bool read_frontier(Relation,GraphHeader *,HeapGate *,const uint64 *,unsigned,Size,Stats *,bool);
extern int lookup_sorted_routes(Relation,GraphHeader *,HeapGate *,const uint64 *,int,Route *);
extern bool lookup_route(Relation,GraphHeader *,HeapGate *,int64,Route *);
#endif
