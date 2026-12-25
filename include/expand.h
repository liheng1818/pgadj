#ifndef PGADJ_EXPAND_H
#define PGADJ_EXPAND_H
#include "postgres.h"
#include "executor/tuptable.h"

/* Flat, versioned, pointer-free plan payload copied as a bytea Const.
 * The SQL marker additionally takes an internal argument to prevent
 * user-supplied payloads. No parser memory survives in the executor. */
#define EXPAND_VERSION 6
#define EXPAND_LIMIT 64
#define EXPAND_COLS 32
#define EXPAND_VID (-1)
#define EXPAND_PROPERTY (-2)
#define EXPAND_LENGTH (-3)
typedef struct ExpandStep {
    int32 type, dir, label;
} ExpandStep;
typedef struct ExpandSpec {
    int64 generation;
    Oid heap, edges;
    int32 version, steps, lo, hi, ncols;
    bool exclude, reach, edge_value, unique_seed;
    ExpandStep step[EXPAND_LIMIT];
    int32 attr[EXPAND_COLS];
    Oid result[EXPAND_COLS];
} ExpandSpec;
typedef struct ExpandStats {
    uint64 batches, packed, opens, routes, xd, dense, leaves, arcs, rejected, rows, ordered;
    uint64 vertex_inline, vertex_heap, edge_inline, edge_heap, node_reads;
} ExpandStats;
typedef struct GraphCursor GraphCursor;
extern void pgadj_expand_init(void);
extern void pgadj_native_binding(int64,Datum *);
extern void pgadj_named_binding(Datum,Datum *);
extern GraphCursor *pgadj_expand_begin(const ExpandSpec *,int64,int,ExpandStats *);
extern bool pgadj_expand_pull(GraphCursor *,TupleTableSlot *);
extern void pgadj_expand_end(GraphCursor *);
#endif
