#pragma once
#include "plan.h"

// Shared by the private PG18 parser and both openGauss builds. Slots are
// logical, never persisted TIDs. Only a running scan may contain references.
enum { GM_STEPS=32, GM_SLOTS=GM_STEPS*2+1 };
typedef enum { GM_VERTEX, GM_EDGE, GM_LIST, GM_PATH } MatchKind;
typedef enum { GM_FIXED, GM_DFS, GM_BFS } Search;
typedef struct {
    const char *name;
    MatchKind kind;
    GraphPlan *fields;             // single owner, existing native column binder
} MatchSlot;
typedef struct {
    int from, edge, to, direction, lo, hi, into;
    Search search;
    int ordinal, reversed;
} MatchStep;
typedef struct {
    int slot;
    Field field;
    const char *alias;
    int count, unique, length, trace;
} MatchColumn;
typedef struct {
    MatchSlot slots[GM_SLOTS];
    MatchStep steps[GM_STEPS];
    MatchColumn cols[MAX_OUTPUTS];
    int nslots, nsteps, anchor, ncols, visible, distinct, nsort, order[MAX_OUTPUTS];
    Input limit, skip;
    int aggregate, traces;
} MatchProgram;

#ifdef __cplusplus
extern "C"
#endif
MatchProgram *og_match(const char *query);
