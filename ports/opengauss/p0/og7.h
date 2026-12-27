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

// Lite omits funcapi.h and nodes/execnodes.h. These layouts match the
// ValuePerCall ABI in build 2397a86f (funcapi.h:56 and execnodes.h:262).
#if __has_include("funcapi.h")
#include "funcapi.h"
#else
struct FuncCallContext {
    uint32 call_cntr, max_calls;
    void *slot, *user_fctx, *attinmeta;
    MemoryContext multi_call_memory_ctx;
    TupleDesc tuple_desc;
};
enum ExprDoneCond { ExprSingleResult, ExprMultipleResult, ExprEndResult };
struct ReturnSetInfo {
    NodeTag type;
    void* econtext;
    TupleDesc expectedDesc;
    int allowedModes, returnMode;
    ExprDoneCond isDone;
    void* setResult;
    TupleDesc setDesc;
};
constexpr int SFRM_ValuePerCall = 1;
extern FuncCallContext* init_MultiFuncCall(FunctionCallInfo);
extern FuncCallContext* per_MultiFuncCall(FunctionCallInfo);
extern void end_MultiFuncCall(FunctionCallInfo, FuncCallContext*);
#endif
static_assert(offsetof(FuncCallContext,user_fctx)==16 &&
              offsetof(FuncCallContext,multi_call_memory_ctx)==32 &&
              offsetof(ReturnSetInfo,isDone)==32, "unsupported SRF ABI");

// Batch memory contexts in builds with an incomplete Lite SDK.
#if __has_include("storage/proc.h")
#include "utils/memutils.h"
#else
enum MemoryContextType { STANDARD_CONTEXT };
extern MemoryContext AllocSetContextCreate(MemoryContext,const char*,Size,Size,Size,
                                           MemoryContextType,Size,bool);
#define MemoryContextReset(c) ((c)->mcxt_methods->mcxt_reset(c))
#endif
