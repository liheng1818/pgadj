#ifndef PGADJ_REACH_H
#define PGADJ_REACH_H
typedef struct Reach Reach;
typedef struct ReachMetrics {
    uint64 opens,edges,rows,degree,ordered,batches;
    int effective;
} ReachMetrics;
extern int pgadj_reach_force;
extern bool pgadj_reach_adaptive;
extern Reach *pgadj_reach_open(Datum *,int,ReachMetrics *);
extern bool pgadj_reach_next(Reach *,uint64 *);
extern void pgadj_reach_close(Reach *);
extern void pgadj_reach_init(void);
#endif
