#pragma once
#include <stdint.h>

/* No server headers here. Parser-owned strings live in the query context. */
typedef struct {
    const char *param;
    int64_t literal;
    int set;
} Input;
typedef enum { READ_GRAPH, NEW_NODE, CHANGE_NODE, DROP_NODE,
               NEW_EDGE, CHANGE_EDGE, DROP_EDGE, MERGE_EDGE } Action;
typedef enum { SOURCE_KEY, SOURCE_TS, PEER_KEY, REL_TS, REL_ID, DEGREE } Field;
enum { MAX_OUTPUTS=6 };
typedef struct {
    const char *vertex, *relation;
    int reltype, physical_edges;
} Mapping;
typedef struct {
    Input key, peer, value, eid, limit, filter;
    Field tested;
    int compare; /* bit mask: less=1, equal=2, greater=4 */
    Action action;
    int expand, reverse, detach, ncols, nsort, physical_edges;
    Field out[MAX_OUTPUTS];
    int order[MAX_OUTPUTS]; /* signed one-based column ordinal */
} GraphPlan;

#ifdef __cplusplus
extern "C"
#endif
void og_bind(const char *query, const Mapping *catalog, GraphPlan *plan);
