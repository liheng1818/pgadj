#pragma once
// One header family for the entire probe. Never include og7.h or PG18 here.
#include "postgres.h"
#include "fmgr.h"
#include "executor/executor.h"
#include "miscadmin.h"
#include "access/tableam.h"
#include "access/ustore/knl_uheap.h"
#include "access/ustore/knl_utuple.h"
#include "access/xact.h"
#include "catalog/namespace.h"
#include "utils/rel.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "utils/snapmgr.h"

namespace native12 {
static_assert(BLCKSZ == 8192 && sizeof(Datum)==8 && sizeof(ItemPointerData)==6, "7.0.0 64-bit layout");
static_assert(sizeof(UHeapTupleData)==72 && offsetof(UHeapTupleData,disk_tuple)==64, "Ustore layout");
static_assert(T_FunctionScan==126 && offsetof(ScanState,ss_ScanTupleSlot)==192, "SPQ layout");

inline void requireAdmin()
{
    if (!superuser()) elog(ERROR, "pgadj_p12: isolated administrator probes only");
}

inline Oid tableId(const char *name)
{
    Oid id=get_relname_relid(name,get_namespace_oid("pgadj_p12",false));
    if (!OidIsValid(id)) elog(ERROR,"pgadj_p12: missing fixture %s",name);
    return id;
}

inline Relation openFixture(LOCKMODE mode=AccessShareLock)
{
    requireAdmin();
    Relation r=relation_open(tableId("vertex"),mode);
    if (r->rd_tam_ops!=TableAmUstore || r->rd_att->natts!=4)
        elog(ERROR,"pgadj_p12: incompatible fixture");
    const Oid types[]={INT8OID,INT8OID,TEXTOID,TEXTARRAYOID};
    for (int i=0;i<4;++i) {
        auto attr=TupleDescAttr(r->rd_att,i);
        if (attr->attisdropped || attr->atttypid!=types[i]) elog(ERROR,"pgadj_p12: fixture column mismatch");
    }
    return r;
}
}
