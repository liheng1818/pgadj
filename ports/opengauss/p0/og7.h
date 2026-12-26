#pragma once
// openGauss 7.0.0 single-node, x86_64 / aarch64, 8 KiB pages.
// The Lite SDK omits access/ustore/knl_utuple.h and tableam.h.
// Keep the small backend ABI used for reading here. Never link a different
// major version against this layout. See 2397a86f knl_utuple.h:144-183.
#include "postgres.h"
#include "fmgr.h"
#include "access/tupdesc.h"
#include "storage/item/itemptr.h"

struct RelationData;
struct SnapshotData;
struct UHeapDiskTupleData {
    ShortTransactionId xid;
    uint16 td_id : 8, reserved : 8;
    uint16 flag, flag2;
    uint8 t_hoff;
    uint8 data[FLEXIBLE_ARRAY_MEMBER];
};
struct UHeapTupleData {
    uint32 disk_tuple_size;
    uint1 tupTableType = UHEAP_TUPLE;
    uint1 tupInfo;
    int2 t_bucketId;
    ItemPointerData ctid;
    Oid table_oid;
    TransactionId t_xid_base, t_multi_base, xmin, xmax;
    uint32 xc_node_id;
    UHeapDiskTupleData* disk_tuple;
};
static_assert(BLCKSZ == 8192 && sizeof(ItemPointerData) == 6 &&
              sizeof(UHeapTupleData) == 72 && offsetof(UHeapTupleData, disk_tuple) == 64 &&
              offsetof(UHeapDiskTupleData, t_hoff) == 10, "unsupported openGauss ABI");

extern Oid get_namespace_oid(const char*, bool);
extern Oid get_relname_relid(const char*, Oid);
extern RelationData* table_open(Oid, int);
extern void table_close(RelationData*, int);
extern bool RelationIsUStoreFormatByOid(Oid);
extern BlockNumber RelationGetNumberOfBlocksInFork(RelationData*, int, bool);
extern SnapshotData* GetActiveSnapshot();
extern bool UHeapFetch(RelationData*, SnapshotData*, ItemPointer, UHeapTupleData*,
                       int*, bool, bool, bool*);
extern void ReleaseBuffer(int);
