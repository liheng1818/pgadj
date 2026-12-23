#ifndef PGADJ08_H
#define PGADJ08_H
#include "postgres.h"
#include "fmgr.h"
#include "utils/rel.h"
#include "miscadmin.h"
#include "storage/bufmgr.h"
#include "access/relation.h"
#include "commands/defrem.h"
#if PG_VERSION_NUM < 180000 || PG_VERSION_NUM >= 190000 || BLCKSZ != 8192
#error "pgadj 0.8-A requires PostgreSQL 18 with 8 KiB blocks"
#endif
enum GraphRole { NODE=1, RXD=2, DENSE=3, VERTEX_BIND=4, EDGE_BIND=5 };
enum GraphPageKind { META_PAGE=1, TEST_BOUNDARY_PAGE=250 };
#define GRAPH_MAGIC 0x50474138U
#define GRAPH_FORMAT 1
#define GRAPH_HEADER_BYTES 128
#define GUARD_ERROR(msg) ereport(ERROR,(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),errmsg("pgadj: %s",msg)))
static inline void admin_only(void) {
    if (!superuser()) ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),errmsg("pgadj A requires a test administrator")));
}
extern void graph_meta_init(Relation r, int64 graph, int64 gen, int role, Oid owner, uint64 entries);
#endif
