#ifndef PGADJ_RXD_H
#define PGADJ_RXD_H
#include "graph.h"
#include "utils/tuplesort.h"

#define XD_CLASSES 9
#define XD_BUDGET 2048
#define XD_DIR_MAX ((XD_BUDGET-16)/24)
#define LEAF_CAP(l) ((BLCKSZ-GRAPH_HEADER_BYTES)/layouts[l].edge_width)

typedef struct Adj {
    uint64 neighbor,eid;
    ItemPointerData root;
    uint16 td;
} Adj;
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
extern void adj_pack(char *,int,const Adj *);
extern void adj_unpack(const char *,int,uint64,Adj *);
extern unsigned pool_width(unsigned used);
extern void pool_open(Pool *,Oid,int,GraphHeader *,bool);
extern bool pool_identity(Page,const GraphHeader *,BlockNumber);
extern void pool_retire(Pool *,GraphRef,uint64);
extern GraphRef pool_write(Pool *,const char *,unsigned);
extern unsigned pool_copy(Pool *,GraphRef,uint64,char *);
extern BlockNumber pool_leaf(Pool *,uint64,uint16,Adj *,unsigned);
extern void read_leaf(Pool *,BlockNumber,uint64,uint16,Adj *,unsigned);
extern void route_write(Pool *,Pool *,uint64,Adj *,unsigned,Route *);
extern Adj *route_read(Pool *,Pool *,uint64,Route *,int,int,unsigned *);
extern void edge_sort_put(Tuplesortstate *,uint64,Adj *);
typedef void (*PublishRoute)(void *,uint64,Route *);
extern void edge_sort_finish(Tuplesortstate *,Pool *,Pool *,PublishRoute,void *,uint64);
#endif
