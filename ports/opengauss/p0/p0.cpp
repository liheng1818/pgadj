#include "og7.h"

extern "C" {
PG_MODULE_MAGIC;
PG_FUNCTION_INFO_V1(p0_ref);
PG_FUNCTION_INFO_V1(p1_pack_peer);
PG_FUNCTION_INFO_V1(p1_peer);
PG_FUNCTION_INFO_V1(p1_type);
PG_FUNCTION_INFO_V1(p0_tid);
PG_FUNCTION_INFO_V1(p0_word);
PG_FUNCTION_INFO_V1(p0_walk);
}

namespace {
// Physical references are scoped to this graph and a visible row. A TID
// can designate a different vertex after deletion. No logical ID is encoded.
// Bits 49..48 store, 47..16 block, 15..0 nonzero RowPtr. Zero = no arc.
enum Store { X1 = 1, XD = 2, Dense = 3 };
constexpr int READ_LOCK = 1;  // AccessShareLock
constexpr unsigned STORE_SHIFT = 48;
constexpr unsigned BLOCK_SHIFT = 16;
const char* const names[] = {nullptr, "x1", "xd", "dense"};
const unsigned widths[] = {0, 16, 192, 128};

int kind(int64 ref) { return int(uint64(ref) >> STORE_SHIFT); }
ItemPointerData position(int64 ref)
{
    if (kind(ref) < X1 || kind(ref) > Dense || !(ref & 0xffff) ||
        BlockNumber(uint64(ref) >> BLOCK_SHIFT) == InvalidBlockNumber)
        elog(ERROR, "pgadj_p0: invalid reference");
    ItemPointerData tid;
    ItemPointerSet(&tid, BlockNumber(uint64(ref) >> BLOCK_SHIFT), ref & 0xffff);
    return tid;
}

// An adjacency always targets X1, so its high 16 bits hold the type
// instead of the store tag. Type 1 preserves the benchmark's X1Ref bits.
constexpr uint64 TID_MASK = (1ULL << STORE_SHIFT) - 1;
int64 peerRef(int64 packed)
{
    if (!packed)
        return 0;
    int64 ref = (int64(X1) << STORE_SHIFT) | (uint64(packed) & TID_MASK);
    position(ref);
    return ref;
}

// Open each store at most once per traversal. The active statement snapshot
// covers all hops. UHeapFetch supplies a private copy, including UNDO versions.
struct Reader {
    SnapshotData* snapshot = GetActiveSnapshot();
    RelationData* rel[4] = {};
    BlockNumber blocks[4] = {};
    alignas(8) char data[BLCKSZ];
    void close()
    {
        for (int i = 1; i <= Dense; i++)
            if (rel[i]) table_close(rel[i], READ_LOCK);
    }
    int64 word(int64 ref, int expected, unsigned index)
    {
        ItemPointerData tid = position(ref);
        int k = kind(ref);
        if (k != expected || index >= widths[k])
            elog(ERROR, "pgadj_p0: invalid store or word");
        if (!rel[k]) {
            Oid oid = get_relname_relid(names[k], get_namespace_oid("pgadj_p0", false));
            if (!OidIsValid(oid)) elog(ERROR, "pgadj_p0: missing store");
            rel[k] = table_open(oid, READ_LOCK);
            if (!RelationIsUStoreFormatByOid(oid)) elog(ERROR, "pgadj_p0: expected Ustore");
            blocks[k] = RelationGetNumberOfBlocksInFork(rel[k], 0, false);
        }
        if (ItemPointerGetBlockNumber(&tid) >= blocks[k])
            elog(ERROR, "pgadj_p0: block outside store");
        UHeapTupleData tuple{};
        tuple.disk_tuple = reinterpret_cast<UHeapDiskTupleData*>(data);
        tuple.t_bucketId = InvalidBktId;
        int buf = 0;
        if (!UHeapFetch(rel[k], snapshot, &tid, &tuple, &buf, false, false, nullptr))
            elog(ERROR, "pgadj_p0: reference not visible in snapshot");
        ReleaseBuffer(buf);
        const unsigned off = tuple.disk_tuple->t_hoff;
        if (off < offsetof(UHeapDiskTupleData, data) ||
            tuple.disk_tuple_size != off + sizeof(int64) * widths[k] ||
            (tuple.disk_tuple->flag & 7) != 0)
            elog(ERROR, "pgadj_p0: unexpected payload (size %u, header %u)",
                 tuple.disk_tuple_size, off);
        // Ustore data is not necessarily aligned.
        int64 value;
        memcpy(&value, data + off + index * sizeof(value), sizeof(value));
        return value;
    }
};
}

extern "C" Datum p1_pack_peer(PG_FUNCTION_ARGS)
{
    int64 ref = PG_GETARG_INT64(0);
    int type = PG_GETARG_INT32(1);
    position(ref);
    if (kind(ref) != X1 || type < 0 || type > 65535)
        elog(ERROR, "pgadj_p0: invalid endpoint or relationship type");
    PG_RETURN_INT64(int64((uint64(type) << STORE_SHIFT) | (uint64(ref) & TID_MASK)));
}

extern "C" Datum p1_peer(PG_FUNCTION_ARGS)
{
    PG_RETURN_INT64(peerRef(PG_GETARG_INT64(0)));
}

extern "C" Datum p1_type(PG_FUNCTION_ARGS)
{
    int64 packed = PG_GETARG_INT64(0);
    if (!packed)
        PG_RETURN_NULL();
    peerRef(packed);
    PG_RETURN_INT32(uint64(packed) >> STORE_SHIFT);
}

extern "C" Datum p0_ref(PG_FUNCTION_ARGS)
{
    int k = PG_GETARG_INT32(0);
    auto t = reinterpret_cast<ItemPointer>(PG_GETARG_POINTER(1));
    if (k < X1 || k > Dense || !ItemPointerIsValid(t) ||
        ItemPointerGetBlockNumber(t) == InvalidBlockNumber)
        elog(ERROR, "pgadj_p0: invalid physical address");
    PG_RETURN_INT64((int64(k) << STORE_SHIFT) |
                   (int64(ItemPointerGetBlockNumber(t)) << BLOCK_SHIFT) | ItemPointerGetOffsetNumber(t));
}

extern "C" Datum p0_tid(PG_FUNCTION_ARGS)
{
    auto t = static_cast<ItemPointer>(palloc(sizeof(ItemPointerData)));
    *t = position(PG_GETARG_INT64(0));
    PG_RETURN_POINTER(t);
}

extern "C" Datum p0_word(PG_FUNCTION_ARGS)
{
    Reader reader;
    int64 ref = PG_GETARG_INT64(0);
    int64 result = reader.word(ref, kind(ref), PG_GETARG_INT32(1));
    reader.close();
    PG_RETURN_INT64(result);
}

// Follow one selected adjacency per hop: inline, XD or hot-node dense shard.
// Only the first hop uses the selected route. Later hops follow X1 inline.
extern "C" Datum p0_walk(PG_FUNCTION_ARGS)
{
    int64 ref = PG_GETARG_INT64(0);
    int hops = PG_GETARG_INT32(1), route = PG_GETARG_INT32(2);
    if (hops < 0 || hops > 100000 || route < -1 || route > 32)
        elog(ERROR, "pgadj_p0: invalid walk arguments");
    Reader reader;
    for (int i = 0; i < hops; ++i) {
        if (i || route == -1) {
            ref = peerRef(reader.word(ref, X1, 6));
        } else if (route == 0) {
            int64 xd = reader.word(ref, X1, 4);
            if (!xd) { reader.close(); PG_RETURN_NULL(); }
            ref = reader.word(xd, XD, 2);
        } else {
            int64 root = reader.word(ref, X1, 5);
            if (!root) { reader.close(); PG_RETURN_NULL(); }
            int64 leaf = reader.word(root, Dense, route);
            ref = reader.word(leaf, Dense, 2);
        }
        if (!ref) { reader.close(); PG_RETURN_NULL(); }
    }
    // Validate visibility even at zero hops. Never derive a vertex key.
    reader.word(ref, X1, 0);
    reader.close();
    PG_RETURN_INT64(ref);
}
