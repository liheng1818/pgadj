#ifndef PGADJ_PROGRAM_H
#define PGADJ_PROGRAM_H
#include "postgres.h"
#include "executor/tuptable.h"
#include "expand.h"
typedef struct GDatabase GDatabase;
typedef struct GEdge {
    int64 id,src,dst,value;
    int kind;
    bool null;
} GEdge;
typedef struct GInfo {
    ExpandStats storage;
    uint64 early,searches,resumes,pruned,index_seeds,heap_scans,stages,groups,paths,visited,returned;
    uint64 frontier,estimate,range_rows,range_hits,range_stops,restarts,anchor_count,probes,hash_hits;
    uint64 seed_rows,seed_rejects,batches,reduced,property_fetches,adjacency_samples,reverse_rows;
    char *ops;
} GInfo;
typedef struct GQuery GQuery;
extern void pgadj_program_init(void);
extern GDatabase *gx_open(ExpandSpec *,GInfo *);
extern void gx_close(GDatabase *);
extern int gx_label(GDatabase *,int64);
extern Datum gx_attr(GDatabase *,int64,int,Oid,bool *);
extern int64 *gx_seeds(GDatabase *,int,int64,int,int *,int,const char *);
extern GEdge *gx_expand(GDatabase *,int64,int,int,int,int *);
typedef struct GTrailCursor GTrailCursor;
extern GTrailCursor *gx_trail_open(GDatabase *,int,int *,int *);
extern void gx_trail_begin(GTrailCursor *,int64);
extern int64 gx_trail_next(GTrailCursor *);
typedef struct GRange GRange;
extern GRange *gx_range_open(GDatabase *,bool,int,int,int64,int *,int,bool);
extern bool gx_range_next(GRange *,int64 *,int64 *,GEdge *);
extern void gx_range_close(GRange *);
extern bool pgadj_frontier_paths,pgadj_trail_batch;
extern GQuery *gx_execute(Datum *,TupleDesc,GInfo *);
extern bool gx_next(GQuery *,TupleTableSlot *);
extern void gx_end(GQuery *);
#endif
