// Only loaded by the isolated P1-2 tests. No changes to pgadj.cypher.
#include "postgres.h"
#include "fmgr.h"
extern "C" { PG_MODULE_MAGIC; }
#include "adapter.h"
using namespace native12;
extern "C" {
PG_FUNCTION_INFO_V1(p12_abi);
Datum p12_abi(PG_FUNCTION_ARGS)
{
    auto r=openFixture();
    Oid oid=RelationGetRelid(r);
    if (!GetActiveSnapshot() || !RelationIsUStoreFormatByOid(oid))
        elog(ERROR,"pgadj_p12: expected active Ustore snapshot");
    relation_close(r,AccessShareLock);
    PG_RETURN_OID(oid);
}
}
#include "params.inc"
#include "scan.inc"
#include "insert.inc"
#include "modify.inc"
#include "locks.inc"
#include "operators.inc"
