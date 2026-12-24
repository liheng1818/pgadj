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
    char *ops;
} GInfo;
typedef struct GQuery GQuery;
extern void pgadj_program_init(void);
extern GDatabase *gx_open(ExpandSpec *,GInfo *);
extern void gx_close(GDatabase *);
extern int gx_label(GDatabase *,int64);
extern Datum gx_attr(GDatabase *,int64,int,Oid,bool *);
extern int64 *gx_seeds(GDatabase *,int,int64,int,int *);
extern GEdge *gx_expand(GDatabase *,int64,int,int,int,int *);
extern GQuery *gx_execute(Datum *,TupleDesc,GInfo *);
extern bool gx_next(GQuery *,TupleTableSlot *);
extern void gx_end(GQuery *);
#endif
