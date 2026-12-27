#pragma once
#include <stdint.h>

/* No server headers here. Parser-owned strings live in the query context. */
typedef struct {
    const char *param;
    int64_t literal;
    int set;
    const char *text, *json;
    int null_value;
} Input;
typedef enum { READ_GRAPH, NEW_NODE, CHANGE_NODE, DROP_NODE,
               NEW_EDGE, CHANGE_EDGE, DROP_EDGE, MERGE_EDGE } Action;
typedef int Field;
enum { SOURCE_KEY, SOURCE_TS, PEER_KEY, REL_TS, REL_ID, DEGREE, SOURCE_LABELS, PEER_LABELS, TYPE_NAME,
       SOURCE_OBJECT, PEER_OBJECT, REL_OBJECT, EXTRA };
typedef enum { SRC, DST, REL } Owner;
enum { MAX_PROPS=32, MAX_TYPES=16, MAX_LABELS=16 };
typedef struct {
    Owner owner;
    const char *name;
} Property;
typedef struct {
    Field field;
    Input input;
    int compare;
} Binding;
enum { MAX_OUTPUTS=12 };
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
    /* Only the EdgeRef installation binds native columns. */
    int create_pair, repeat;
    int native, nprops, ntests, nwrites, ntypes, merge_keys;
    const char *labels[2][MAX_LABELS], *types[MAX_TYPES];
    int nlabels[2], edit_count, remove_labels;
    const char *edited[MAX_LABELS];
    Property props[MAX_PROPS];
    Binding tests[MAX_PROPS], writes[MAX_PROPS];
} GraphPlan;

#ifdef __cplusplus
extern "C"
#endif
void og_bind(const char *query, const Mapping *catalog, GraphPlan *plan);
