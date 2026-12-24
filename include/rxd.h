#ifndef PGADJ_RXD_H
#define PGADJ_RXD_H
#include "graph.h"
#include "storage/buffile.h"
#include "utils/tuplesort.h"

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
typedef struct Pool {
    Relation r;
    GraphHeader meta;
    BlockNumber hints[XD_CLASSES];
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
extern int adj_cmp(Adj *,Adj *);
extern void adj_pack(char *,const GraphHeader *,const Adj *);
extern void adj_unpack(const char *,int,uint64,Adj *);
extern unsigned pool_width(unsigned used);
extern void pool_open(Pool *,Oid,int,GraphHeader *,bool);
extern bool pool_identity(Page,const GraphHeader *,BlockNumber);
extern void pool_retire(Pool *,GraphRef,uint64);
extern GraphRef pool_write(Pool *,const char *,unsigned);
/* The returned RXD cell is valid only under the caller's shared buffer lock. */
extern const char *pool_slot(Pool *,GraphRef,uint64,Buffer *,unsigned *);
extern void adj_unpack_group(const char *,int,uint64,unsigned,unsigned,const char *,Adj *);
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
    uint64 directories,branches,leaves,checks,probes,rows,terminal_pages,terminal_rows;
    uint64 property_decodes,packed_keys;
    bool project;
    int filter_type,filter_dir;
} Stats;
typedef struct DenseCursor {
    DenseGroup group;
    BlockNumber next;
    unsigned pos,n;
    uint64 seen,goal;
    Adj page[504];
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
    bool started;
} Stream;
extern Buffer pool_get(Pool *,BlockNumber,int);
extern BlockNumber pool_add(Pool *,int,unsigned,unsigned,uint64);
extern void run_take(Run *,Adj *,unsigned);
extern DenseGroup dense_build(Pool *,uint64,unsigned,Run *,uint64,int);
extern GraphRef directory_write(Pool *,uint64,DenseGroup *,unsigned);
extern DenseGroup *directory_read(Pool *,uint64,GraphRef,int,unsigned *,Stats *);
extern unsigned dense_verify(Pool *,uint64,DenseGroup *);
extern void stream_init(Stream *,Pool *,Pool *,uint64,Route *,int,int,Stats *);
extern void stream_rewind(Stream *,uint64);
extern unsigned stream_batch(Stream *,const Adj **);
extern bool stream_next(Stream *,Adj *);
extern void stream_free(Stream *);
extern Adj *route_read(Pool *,Pool *,uint64,Route *,int,int,unsigned *);
extern void edge_sort_put(Tuplesortstate *,uint64,Adj *);
typedef void (*PublishRoute)(void *,uint64,Route *);
extern void edge_sort_finish(Tuplesortstate *,Pool *,Pool *,PublishRoute,void *,uint64);
/* One visibility-map buffer per heap and per reader. Never cache a VM
 * bit across tuples, statements, graph generations or relations. */
typedef struct HeapGate {
    Relation heap;
    BlockNumber blocks;
    Buffer vm;
    uint64 hits,fetches;
    bool enabled;
    Stats *projection;
} HeapGate;
extern bool graph_vm_hit(HeapGate *,const ItemPointerData *);
extern bool validate_terminals(Relation,GraphHeader *,HeapGate *,const uint64 *,unsigned,Size,Stats *);
extern bool lookup_route(Relation,GraphHeader *,HeapGate *,int64,Route *);
#endif
