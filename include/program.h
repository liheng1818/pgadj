#ifndef PGADJ_PROGRAM_H
#define PGADJ_PROGRAM_H
#include "postgres.h"
#include "utils/array.h"

#include "executor/tuptable.h"
#include "expand.h"
typedef struct GDatabase GDatabase;
typedef struct GEdge {
    int64 id,src,dst,value;
    int kind;
    bool null,loaded;
    ItemPointerData root;
} GEdge;
typedef struct GInfo {
    ExpandStats storage;
    uint64 early,searches,resumes,pruned,index_seeds,heap_scans,stages,groups,paths,visited,returned;
    uint64 frontier,estimate,range_rows,range_hits,range_stops,restarts,anchor_count,probes,hash_hits;
    uint64 seed_rows,seed_rejects,batches,reduced,property_fetches,adjacency_samples,reverse_rows;
    uint64 ir_edges,ir_matches,semi_hits,semi_builds,exact_edges,verified;
    bool linear;
    uint64 alternatives,denied,sample_min,sample_max,sample_capped,cache_hits,cache_misses,heap_updates;
    uint64 guard_rejects,guard_edges;
    uint64 deferred,late_reads;
    uint64 edge_rejects,binding_hits;
    uint64 pairs,distance_only,wave_hits,wave_stops;
    uint64 syntax_hits,plan_hits,invalidations,candidates,reorders,budget_skips;
    uint64 tid_windows,tid_keys,tid_bytes,heap_runs,common,factored,products,materialized,peak;
    uint64 pruned_cols,skipped_payloads,seeks,streams,stops;
    uint64 correlation_hits,correlation_builds,correlation_fallbacks,predicate_hits,predicate_misses;
    uint64 route_keys,route_blocks;
    uint64 reach_reuse,reach_visits,reach_cycles;
    uint64 forwarded,counted,visited_bytes,bitmap_sorts,model_hits;
    uint64 vector_rows,heap_us,publish_us,heap_wal,publish_wal,changed_arcs;
    uint64 prefix_us,detach_us,prelock_us,dense_edits,sparse_edits;
    uint64 delete_inputs,detach_visits,delete_edge_keys,write_locks,write_batches;
    char *ops,*choices;
} GInfo;
typedef struct GEstimate {
    double rows,work;
    bool known,adaptive;
} GEstimate;
extern GEstimate gx_estimate(Datum);
typedef struct GQuery GQuery;
#include "utils/jsonb.h"
extern void gx_write(Datum *,TupleTableSlot *,GInfo *);
typedef struct GDml {
    Oid v,e,vi,ei,node,xd,ds;
    int64 graph,gen;
    bool ready,prelocked;
    GInfo *profile;
    ArrayType *assignments;
} GDml;
extern void pgadj_write_binding(Datum,GDml *);
extern GDml gx_validated_binding(GDatabase *);
extern int64 pgadj_dml(GDml *,Datum,const char *,ArrayType *,const char *,text *,ArrayType *);
extern bool pgadj_correlate,pgadj_predicate_cache;
extern bool pgadj_sorted_routes;
extern bool pgadj_reach_sets;
extern void pgadj_program_init(void);
extern GDatabase *gx_open(ExpandSpec *,GInfo *);
extern void gx_close(GDatabase *);
extern void gx_read_stats(GDatabase *,ExpandStats *);
extern void gx_explain_stats(GQuery *,ExpandStats *);
extern int gx_label(GDatabase *,int64);
extern uint64 gx_tid(GDatabase *,int64);
extern Datum gx_attr(GDatabase *,int64,int,Oid,bool *);
extern int64 *gx_seeds(GDatabase *,int,int64,int,int *,int,const char *);
extern bool pgadj_endpoint_batches,pgadj_distinct_fusion;
extern int64 *gx_index_seeds(GDatabase *,int,int64,int,int *);
extern bool pgadj_endpoint_guard,pgadj_late_topk,pgadj_reverse_membership,pgadj_distance_fusion,pgadj_traversal_filters;
/* True asks the reader to finish this breadth layer, including ties. */
typedef bool (*GEndpointSink)(void *,const uint64 *,int,int);
extern int gx_endpoints(GDatabase *,int64,int,int,int,GEndpointSink,void *);
extern GEdge *gx_expand(GDatabase *,int64,int,int,int,int *);
typedef struct GArcCursor GArcCursor;
extern GArcCursor *gx_cursor_open(GDatabase *,int64,int,int,int,int64);
extern bool gx_cursor_next(GArcCursor *,GEdge *);
extern void gx_cursor_close(GArcCursor *);
extern Jsonb *gx_edge_json(GDatabase *,GEdge *,int,bool);
typedef struct GTrailCursor GTrailCursor;
extern GTrailCursor *gx_trail_open(GDatabase *,int,int *,int *);
extern void gx_trail_stage(GTrailCursor *,const uint64 *,int);
extern void gx_trail_begin(GTrailCursor *,int64);
extern int64 gx_trail_next(GTrailCursor *);
typedef struct GRange GRange;
extern GRange *gx_range_open(GDatabase *,bool,int,int,int64,int *,int,bool);
extern bool gx_range_next(GRange *,int64 *,int64 *,GEdge *);
extern double gx_population(GDatabase *,bool,int);
extern bool gx_hot_field(GDatabase *,bool,int);
extern bool pgadj_verify_estimates;
extern double gx_range_estimate(GRange *,int,int64,double *);
extern int gx_degree(GDatabase *,int64,int,int,int);
extern void gx_range_close(GRange *);
extern bool pgadj_pattern_search,pgadj_plan_cache;
extern bool pgadj_bidirectional,pgadj_factor,pgadj_batch_tid;
extern bool pgadj_frontier_paths,pgadj_trail_batch,pgadj_graph_costs;
extern GQuery *gx_execute(Datum *,TupleDesc,GInfo *,bool,bool *);
extern bool gx_next(GQuery *,TupleTableSlot *);
extern void gx_end(GQuery *);
#endif
