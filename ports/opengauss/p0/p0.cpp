#include "og7.h"

extern "C" {
PG_MODULE_MAGIC;
PG_FUNCTION_INFO_V1(p0_ref);
PG_FUNCTION_INFO_V1(p0_tid);
PG_FUNCTION_INFO_V1(p0_word);
PG_FUNCTION_INFO_V1(p0_walk);
}

namespace {
// 31-bit immutable key | 2-bit store | 22-bit block | 8-bit offset.
// The key is never reissued for a different object in this P0 graph.
// P0 references are private to a single database fixture.
enum Store { X1 = 1, XD = 2, Dense = 3 };
constexpr int READ_LOCK = 1;  // AccessShareLock
constexpr uint64 BLOCK_MASK = (1ULL << 22) - 1;
constexpr int64 ROOT_KEY = 2147483647;
const char* const names[] = {nullptr, "x1", "xd", "dense"};
const unsigned widths[] = {0, 16, 192, 128};

int kind(int64 ref) { return int((uint64(ref) >> 30) & 3); }
int64 key(int64 ref) { return ref >> 32; }
ItemPointerData position(int64 ref)
{
    if (ref <= 0 || !kind(ref) || !key(ref) || !(ref & 255))
        elog(ERROR, "pgadj_p0: invalid reference");
    ItemPointerData tid;
    ItemPointerSet(&tid, (uint64(ref) >> 8) & BLOCK_MASK, ref & 255);
    return tid;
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
        int64 owner, value;
        memcpy(&owner, data + off, sizeof(owner));
        if (owner != key(ref)) elog(ERROR, "pgadj_p0: stale reference");
        memcpy(&value, data + off + index * sizeof(value), sizeof(value));
        return value;
    }
};
}

extern "C" Datum p0_ref(PG_FUNCTION_ARGS)
{
    int k = PG_GETARG_INT32(0);
    int64 id = PG_GETARG_INT64(1);
    auto t = reinterpret_cast<ItemPointer>(PG_GETARG_POINTER(2));
    if (k < X1 || k > Dense || id <= 0 || id > ROOT_KEY || !ItemPointerIsValid(t) ||
        ItemPointerGetBlockNumber(t) > BLOCK_MASK || ItemPointerGetOffsetNumber(t) > 255)
        elog(ERROR, "pgadj_p0: address exceeds P0 limits");
    PG_RETURN_INT64((id << 32) | (int64(k) << 30) |
                   (int64(ItemPointerGetBlockNumber(t)) << 8) | ItemPointerGetOffsetNumber(t));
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
            ref = reader.word(ref, X1, 6);
        } else if (route == 0) {
            int64 xd = reader.word(ref, X1, 4);
            if (key(xd) != key(ref)) elog(ERROR, "pgadj_p0: wrong XD owner");
            ref = reader.word(xd, XD, 2);
        } else {
            int64 root = reader.word(ref, X1, 5);
            if (key(ref) != 1 || key(root) != ROOT_KEY) elog(ERROR, "pgadj_p0: wrong dense owner");
            int64 leaf = reader.word(root, Dense, route);
            if (key(leaf) != route) elog(ERROR, "pgadj_p0: wrong dense shard");
            ref = reader.word(leaf, Dense, 2);
        }
    }
    int64 vid = reader.word(ref, X1, 0);
    reader.close();
    PG_RETURN_INT64(vid);
}
