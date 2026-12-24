#ifndef PGADJ_CANDIDATE_H
#define PGADJ_CANDIDATE_H
/* Private per-FmgrInfo state. The seven-argument function owns fn_extra.
 * Never use a backend-global hint across nested executor invocations. */
typedef struct CandidateRun {
    bool meet;
    uint64 probes,edges,hits,frontier,remaining,depth;
} CandidateRun;
extern void pgadj_candidate_init(void);
#endif
