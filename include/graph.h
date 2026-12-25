#ifndef PGADJ08_H
#define PGADJ08_H
#include "postgres.h"
#include "fmgr.h"
#include "utils/rel.h"
#include "miscadmin.h"
#include "storage/bufmgr.h"
#include "access/relation.h"
#include "commands/defrem.h"
#if PG_VERSION_NUM < 180000 || PG_VERSION_NUM >= 190000 || BLCKSZ != 8192
#error "pgadj 0.8 requires PostgreSQL 18 with 8 KiB blocks"
#endif
enum GraphRole { NODE=1, RXD=2, DENSE=3, VERTEX_BIND=4, EDGE_BIND=5 };
enum GraphPageKind { META_PAGE=1, NODE_PAGE=2, RXD_PAGE=3, DDIR_PAGE=4, DLEAF_PAGE=5, DINTERNAL_PAGE=6, DDIR_ROOT=7, DDIR_LEAF=8, DPAIR_PAGE=9, TID_LOG_PAGE=10, TEST_BOUNDARY_PAGE=250 };
#define GRAPH_MAGIC 0x50474138U
#define GRAPH_FORMAT 1
#define GRAPH_HEADER_BYTES 128
#define NODE_WIDTH_C32 80U
#define NODE_WIDTH_W64 104U
#define GUARD_ERROR(msg) ereport(ERROR,(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),errmsg("pgadj: %s",msg)))
static inline void admin_only(void) {
    if (!superuser()) ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),errmsg("pgadj requires a test administrator")));
}

enum LayoutId { CONTROL=0, C32=1, W64=2 };
typedef struct GraphHeader {
    uint32 magic;
    uint16 version;
    uint8 role;
    uint8 kind;
    uint64 generation;
    uint64 graph;
    uint32 flags;
    uint32 count;
    uint32 block;
    uint32 pagesize;
    uint32 owner;
    uint32 self;
    uint64 nentries;
    uint64 marker;
    uint64 system_id;
    uint64 creator_xid;
    uint32 db;
    uint32 space;
    uint32 fileno;
    uint32 stage;
    union {
        uint8 reserved[8];    /* RXD and Dense data pages */
        uint64 vertex_attr;   /* all metapages and NODE pages */
    };
} GraphHeader;
StaticAssertDecl(SizeOfPageHeaderData == 24, "PG header");
StaticAssertDecl(sizeof(GraphHeader) == 104, "graph header");
StaticAssertDecl(offsetof(GraphHeader, generation)==8 && offsetof(GraphHeader, flags)==24, "header offsets");
typedef struct GraphLayout {
    uint16 layout_id, node_width, edge_width, key_width;
    uint32 block_bytes, sparse_budget, coverage_hash, vertex_column;
} GraphLayout;
StaticAssertDecl(sizeof(GraphLayout)==24, "layout descriptor");
static inline GraphHeader *header(Page p) {
    return (GraphHeader *) ((char *)p + SizeOfPageHeaderData);
}

extern const GraphLayout layouts[3];

/* Coverage word: the high half is the edge heap attnum and the low half
 * is the (undirected) relationship type. Zero keeps the F3 byte format.
 * Persist it both in the layout descriptor and the versioned page tag. */
#define G4_TAG 0xd0000000U
#define G3_TAG 0xc0000000U
#define COVER_MASK 0x0fffffffU
static inline bool valid_cover(uint32 c) {
    return !c || ((c>>16)>0 && (c>>16)<=1600 && (c&65535)>0 && (c&65535)<=32767);
}
static inline uint32 page_tag(int layout,uint32 cover,uint32 vertex_attr) {
    if(vertex_attr) return G4_TAG|cover;
    return cover ? (G3_TAG|cover) : (layout ? 0x080d0001U : 0x080a0001U);
}
static inline uint32 coverage(const GraphHeader *h) {
    uint32 tag=h->stage & ~COVER_MASK;
    return tag==G3_TAG || tag==G4_TAG ? h->stage & COVER_MASK : 0;
}
static inline bool covered(const GraphHeader *h,unsigned td) {
    return (td>>1)!=0 && (td>>1)==(coverage(h)&65535);
}
static inline unsigned edge_stride(const GraphHeader *h,unsigned td) {
    return layouts[h->flags].edge_width+(covered(h,td) ? 8 : 0);
}
extern bool pgadj_tid_log_valid(Relation,const GraphHeader *);
extern void pgadj_link_vertex(Relation,Oid);
extern void pgadj_vacuum_inline(Relation,Relation);
extern bool pgadj_capture(Relation,Relation,Datum *,bool *,ItemPointer);
extern void graph_meta_init(Relation r, int64 graph, int64 gen, int role, Oid owner, uint64 entries, int layout, int64 maxvid, uint32 cover, uint32 vertex_attr);
extern uint32 pgadj_pool_size(Relation,GraphHeader *);
extern void write_page(Relation r,BlockNumber blk,const GraphHeader *h);
extern GraphHeader check_page(Relation r,BlockNumber blk,int64 graph,int64 gen,int role,Oid owner);
extern Relation open_part(Oid id,int role,LOCKMODE mode);
extern bool node_identity(Page p,const GraphHeader *meta,BlockNumber blk,Oid heap);
extern BlockNumber node_last(int layout,int64 maxvid);
struct IndexInfo;
extern double graph_build_nodes(Relation t, Relation i,struct IndexInfo *info, Oid node, int64 graph, int64 gen,
                                int role,int layout,Oid vertex,Oid xd,Oid dense,uint64 *roots,const AttrNumber *extra);
#endif
