#include <initializer_list>
#include <climits>
#ifdef PGADJ_PROFILE_EDGE_UPDATE
#include <time.h>
#endif
#include "postgres.h"
#include "fmgr.h"
extern "C" { PG_MODULE_MAGIC; }
#include "og7.h"
#include "engine/dml.h"
#include "spi7.h"
#include "utils/array.h"

extern "C" {
PG_FUNCTION_INFO_V1(p13_check_writer);
PG_FUNCTION_INFO_V1(p13_lock_ref);
PG_FUNCTION_INFO_V1(p0_ref);
PG_FUNCTION_INFO_V1(p1_pack_peer);
PG_FUNCTION_INFO_V1(p1_peer);
PG_FUNCTION_INFO_V1(p1_type);
PG_FUNCTION_INFO_V1(p0_tid);
PG_FUNCTION_INFO_V1(p4_edge_ref);
PG_FUNCTION_INFO_V1(p4_edge_tid);
PG_FUNCTION_INFO_V1(p4_bucket);
PG_FUNCTION_INFO_V1(p4_route);
PG_FUNCTION_INFO_V1(p0_word);
PG_FUNCTION_INFO_V1(p0_walk);
PG_FUNCTION_INFO_V1(p1_frame);
PG_FUNCTION_INFO_V1(p1_edit);
PG_FUNCTION_INFO_V1(p2_bucket);
PG_FUNCTION_INFO_V1(p2_record);
PG_FUNCTION_INFO_V1(p2_route);
PG_FUNCTION_INFO_V1(p2_scan);
PG_FUNCTION_INFO_V1(p2_neighbors);
PG_FUNCTION_INFO_V1(p2_profile);
PG_FUNCTION_INFO_V1(p2_shard_scan);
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
constexpr int INLINE = 5;
constexpr int MAX_ARCS = 94;
constexpr int HEADER = 4;
constexpr int MAX_WORDS = HEADER + 2 * MAX_ARCS;
constexpr Oid INT8_TYPE = 20;
const unsigned widths[] = {0, 16, MAX_WORDS, 128};
static_assert(sizeof(Datum) == sizeof(int64), "64-bit server required");

int kind(int64 ref) { return int(uint64(ref) >> STORE_SHIFT); }
ItemPointerData decodeTid(int64 ref)
{
    if (!(ref & 0xffff) ||
        BlockNumber(uint64(ref) >> BLOCK_SHIFT) == InvalidBlockNumber)
        elog(ERROR, "pgadj_p0: invalid reference");
    ItemPointerData tid;
    ItemPointerSet(&tid, BlockNumber(uint64(ref) >> BLOCK_SHIFT), ref & 0xffff);
    return tid;
}

ItemPointerData position(int64 ref)
{
    if (kind(ref)<X1 || kind(ref)>Dense)
        elog(ERROR,"pgadj_p0: invalid store");
    return decodeTid(ref);
}

// Positive magnitude: tag 5 (9 bits), stable bucket (6), Ustore TID (48).
// Negate the entire reference for incoming arcs. Reject the old P4-0 tag.
// Separate SQL bindings keep every positive bigint legal in the EID profile.
constexpr unsigned TAG_SHIFT = STORE_SHIFT + 6;
constexpr int64 EDGE_TAG = int64(5) << TAG_SHIFT;
ItemPointerData edgePosition(int64 ref)
{
    if ((uint64(ref) >> TAG_SHIFT) != 5)
        elog(ERROR,"pgadj: invalid EdgeRef tag, rebuild the graph index");
    return decodeTid(ref);
}
int edgeBucket(int64 ref)
{
    edgePosition(ref);
    return kind(ref) & 63;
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

// Mutable frame: [0, owner X1Ref, capacity, size, (packed peer, signed EID)...].
// A five-slot frame exists only in memory. Larger frames are stored in one
// uncompressed, one-dimensional Ustore array. Array offsets here are zero based.
bool validCapacity(int64 cap)
{
    return cap == INLINE || cap == 14 || cap == 30 || cap == 62 || cap == MAX_ARCS;
}

struct Frame {
    int64 w[MAX_WORDS];

    int capacity() const { return int(w[2]); }
    int count() const { return int(w[3]); }
    int64* pairAt(int i) { return w + HEADER + i*2; }

    void check(int words, int64 owner) const
    {
        if (w[0] || w[1] != owner || !validCapacity(w[2]) ||
            words != HEADER + 2*capacity() || w[3] < 0 || w[3] > w[2])
            elog(ERROR, "pgadj_p0: wrong owner or malformed sparse frame");
    }

    ArrayType* array() const
    {
        Datum elements[MAX_WORDS];
        int n = HEADER + 2*capacity();
        for (int i=0; i<n; ++i)
            elements[i] = Int64GetDatum(w[i]);
        return construct_array(elements, n, INT8_TYPE, sizeof(int64), true, 'd');
    }
};

int readArray(ArrayType* a, int64* out)
{
    if (ARR_NDIM(a) != 1 || ARR_HASNULL(a) || ARR_ELEMTYPE(a) != INT8_TYPE ||
        ARR_LBOUND(a)[0] != 1 || ARR_DIMS(a)[0] < HEADER || ARR_DIMS(a)[0] > MAX_WORDS ||
        VARSIZE(a) != ARR_OVERHEAD_NONULLS(1) + sizeof(int64)*ARR_DIMS(a)[0])
        elog(ERROR, "pgadj_p0: malformed adjacency array");
    int n = ARR_DIMS(a)[0];
    memcpy(out, ARR_DATA_PTR(a), sizeof(int64)*n);
    return n;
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
            if (rel[i]) relation_close(rel[i], READ_LOCK);
    }
    int load(int64 ref, int expected, int64* words)
    {
        ItemPointerData tid = position(ref);
        int k = kind(ref);
        if (k != expected)
            elog(ERROR, "pgadj_p0: invalid store or word");
        if (!rel[k]) {
            Oid oid = get_relname_relid(names[k], get_namespace_oid("pgadj_p0", false));
            if (!OidIsValid(oid)) elog(ERROR, "pgadj_p0: missing store");
            rel[k] = relation_open(oid, READ_LOCK);
            if (!RelationIsUStoreFormatByOid(oid)) elog(ERROR, "pgadj_p0: expected Ustore");
            blocks[k] = RelationGetNumberOfBlocks(rel[k]);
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
        if (off < offsetof(UHeapDiskTupleData, data) || off > tuple.disk_tuple_size)
            elog(ERROR, "pgadj_p0: unexpected tuple header");
        unsigned size = tuple.disk_tuple_size - off;
        if (k == XD) {
            // knl_utuple aligns the sole bigint[] datum from t_hoff.
            // The fixed bigints in X1 and Dense have no such padding.
            unsigned start = MAXALIGN(off);
            if ((tuple.disk_tuple->flag & 7) != 2 ||
                start + ARR_OVERHEAD_NONULLS(1) > tuple.disk_tuple_size)
                elog(ERROR, "pgadj_p0: expected inline XD array");
            auto a = reinterpret_cast<ArrayType*>(data + start);
            if (!VARATT_IS_4B_U(a) || VARSIZE(a) != tuple.disk_tuple_size - start)
                elog(ERROR, "pgadj_p0: compressed or invalid XD array");
            int n = readArray(a, words);
            if (n != 32 && n != 64 && n != 128 && n != MAX_WORDS)
                elog(ERROR, "pgadj_p0: invalid XD size");
            return n;
        }
        if (size != sizeof(int64)*widths[k] || (tuple.disk_tuple->flag & 7) != 0)
            elog(ERROR, "pgadj_p0: unexpected payload");
        memcpy(words, data + off, size);
        return widths[k];
    }

    int64 word(int64 ref, int expected, unsigned index)
    {
        int64 words[MAX_WORDS];
        if (index >= unsigned(load(ref, expected, words)))
            elog(ERROR, "pgadj_p0: word out of range");
        return words[index];
    }

    void sparse(int64 ref, const int64* x, Frame& f)
    {
        if (x[0])
            elog(ERROR, "pgadj_p0: expected mutable sparse X1");
        if (x[4]) {
            int n = load(x[4], XD, f.w);
            f.check(n, ref);
        } else {
            f.w[0] = 0;
            f.w[1] = ref;
            f.w[2] = INLINE;
            f.w[3] = 0;
            memcpy(f.pairAt(0), x + 6, INLINE * 2 * sizeof(int64));
            while (f.count() < INLINE && f.pairAt(f.count())[0])
                ++f.w[3];
        }
    }
};

#include "dense.h"
#include "cursor.h"
#include "engine/images.h"
#include "engine/catalog.h"
#include "engine/parameters.h"
#include "engine/access.h"
#include "read.h"
#include "engine/locks.h"
#include "engine/projection.h"
#include "engine/vertex.h"
#include "write.h"
}

extern "C" Datum p2_bucket(PG_FUNCTION_ARGS)
{
    PG_RETURN_INT32(bucket(PG_GETARG_INT64(0)));
}

extern "C" Datum p13_check_writer(PG_FUNCTION_ARGS)
{
    checkGraphWriter();
    PG_RETURN_VOID();
}

extern "C" Datum p13_lock_ref(PG_FUNCTION_ARGS)
{
    lockOwner(PG_GETARG_INT64(0),PG_GETARG_BOOL(1));
    PG_RETURN_VOID();
}

extern "C" Datum p2_record(PG_FUNCTION_ARGS)
{
    Reader r;
    DenseBlock b;
    b.read(r,PG_GETARG_INT64(0),PG_GETARG_INT64(1));
    r.close();
    Datum values[128];
    for (int i=0;i<128;++i) values[i]=Int64GetDatum(b.w[i]);
    PG_RETURN_ARRAYTYPE_P(construct_array(values,128,INT8_TYPE,sizeof(int64),true,'d'));
}

extern "C" Datum p4_bucket(PG_FUNCTION_ARGS)
{
    PG_RETURN_INT32(edgeBucket(PG_GETARG_INT64(0)));
}

static Datum routeBucket(FunctionCallInfo fcinfo, int index)
{
    Reader r;
    int64 x[16], owner=PG_GETARG_INT64(0);
    int t=PG_GETARG_INT32(1);
    if (t<0 || t>65535) elog(ERROR,"pgadj: invalid relationship type");
    r.load(owner,X1,x);
    if (x[0]) elog(ERROR,"pgadj: fixed graph");
    DenseCursor cursor(r,owner,DenseCursor::ARCS,t);
    int64 result=cursor.route(x[5],t,index,PG_NARGS()>3 ? PG_GETARG_INT32(3) : 0);
    r.close();
    PG_RETURN_INT64(result);
}

extern "C" Datum p2_route(PG_FUNCTION_ARGS)
{
    return routeBucket(fcinfo,bucket(PG_GETARG_INT64(2)));
}

extern "C" Datum p4_route(PG_FUNCTION_ARGS)
{
    return routeBucket(fcinfo,edgeBucket(PG_GETARG_INT64(2)));
}

extern "C" Datum p2_shard_scan(PG_FUNCTION_ARGS)
{
    Reader r;
    DenseCursor cursor(r,PG_GETARG_INT64(0),PG_GETARG_BOOL(2) ? DenseCursor::REFS : DenseCursor::ARCS);
    cursor.scanShard(PG_GETARG_INT64(1));
    r.close();
    PG_RETURN_ARRAYTYPE_P(cursor.array());
}

static ArrayType *scanWords(int64 owner,int type,int direction,int mode)
{
    Reader r;
    int64 x[16];
    if (mode<DenseCursor::ARCS || mode>DenseCursor::GROUP_REFS)
        elog(ERROR,"pgadj: invalid scan mode");
    r.load(owner,X1,x);
    if (x[0]) elog(ERROR,"pgadj: fixed graph");
    DenseCursor cursor(r,owner,DenseCursor::Mode(mode),type,direction);
    // A type lives entirely on one side. A filtered Dense scan (even an
    // empty group) never needs the owner's sparse XD.
    bool typed = cursor.filter>=0 && (mode==DenseCursor::ARCS || mode==DenseCursor::COUNTS);
    if (typed && x[5]) cursor.visit(x[5]);
    if (!cursor.foundType && (mode==DenseCursor::ARCS || mode==DenseCursor::COUNTS)) {
        Frame f;
        r.sparse(owner,x,f);
        cursor.sparse(f);
    }
    if (!typed && x[5]) cursor.visit(x[5]);
    if (mode==DenseCursor::COUNTS)
        for (int i=0; i<3; ++i) cursor.append(cursor.counts[i]);
    r.close();
    return cursor.array();
}

extern "C" Datum p2_scan(PG_FUNCTION_ARGS)
{
    PG_RETURN_ARRAYTYPE_P(scanWords(PG_GETARG_INT64(0),PG_GETARG_INT32(1),
                                   PG_GETARG_INT32(2),PG_GETARG_INT32(3)));
}

extern "C" Datum p1_frame(PG_FUNCTION_ARGS)
{
    int64 ref = PG_GETARG_INT64(0);
    int64 x[16];
    Reader reader;
    Frame f;
    reader.load(ref, X1, x);
    reader.sparse(ref, x, f);
    reader.close();
    PG_RETURN_ARRAYTYPE_P(f.array());
}

// Build a private post-image. SQL publishes it only after both endpoints
// have been resolved; transaction rollback covers the entire mutation.
extern "C" Datum p1_edit(PG_FUNCTION_ARGS)
{
    Frame f{};
    int n = readArray(PG_GETARG_ARRAYTYPE_P(0), f.w);
    f.check(n, PG_GETARG_INT64(1));
    int64 peer = PG_GETARG_INT64(2);
    int64 eid = PG_GETARG_INT64(3);
    if (!peerRef(peer) || !eid)
        elog(ERROR, "pgadj_p0: empty arc");
    if (PG_GETARG_BOOL(4)) {
        int i = 0;
        while (i < f.count() && (f.pairAt(i)[0] != peer || f.pairAt(i)[1] != eid))
            ++i;
        if (i == f.count())
            elog(ERROR, "pgadj_p0: missing reverse adjacency");
        --f.w[3];
        // Adjacency is unordered. Fill one hole with the last pair.
        int64* last = f.pairAt(f.count());
        f.pairAt(i)[0] = last[0];
        f.pairAt(i)[1] = last[1];
        last[0] = last[1] = 0;
        // Hysteresis keeps +/- one edge near the upper limit in one class.
        switch (f.capacity()) {
            case 94: if (f.count() <= 46) f.w[2] = 62; break;
            case 62: if (f.count() <= 22) f.w[2] = 30; break;
            case 30: if (f.count() <= 10) f.w[2] = 14; break;
            case 14: if (f.count() <= 3) f.w[2] = INLINE; break;
        }
    } else {
        if (f.count() == f.capacity()) {
            switch (f.capacity()) {
                case INLINE: f.w[2] = 14; break;
                case 14: f.w[2] = 30; break;
                case 30: f.w[2] = 62; break;
                case 62: f.w[2] = MAX_ARCS; break;
                default: elog(ERROR, "pgadj_p0: sparse capacity exceeded (94), Dense required");
            }
        }
        int64* pair = f.pairAt(f.count());
        pair[0] = peer;
        pair[1] = eid;
        ++f.w[3];
    }
    PG_RETURN_ARRAYTYPE_P(f.array());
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

extern "C" Datum p4_edge_ref(PG_FUNCTION_ARGS)
{
    auto t = reinterpret_cast<ItemPointer>(PG_GETARG_POINTER(0));
    if (!ItemPointerIsValid(t) || ItemPointerGetBlockNumber(t)==InvalidBlockNumber)
        elog(ERROR,"pgadj: invalid edge TID");
    const int64 tid=(int64(ItemPointerGetBlockNumber(t))<<BLOCK_SHIFT) | ItemPointerGetOffsetNumber(t);
    // Only new edges derive a bucket from their TID. Moves keep the old one.
    const int route=PG_NARGS()==2 ? edgeBucket(PG_GETARG_INT64(1)) : bucket(tid);
    PG_RETURN_INT64(EDGE_TAG | (int64(route)<<STORE_SHIFT) | tid);
}

extern "C" Datum p4_edge_tid(PG_FUNCTION_ARGS)
{
    auto t = static_cast<ItemPointer>(palloc(sizeof(ItemPointerData)));
    *t = edgePosition(PG_GETARG_INT64(0));
    PG_RETURN_POINTER(t);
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
// Only the first hop uses the selected route. Later mutable hops auto-route.
extern "C" Datum p0_walk(PG_FUNCTION_ARGS)
{
    int64 ref = PG_GETARG_INT64(0);
    int hops = PG_GETARG_INT32(1), route = PG_GETARG_INT32(2);
    if (hops < 0 || hops > 100000 || route < -1 || route > 32)
        elog(ERROR, "pgadj_p0: invalid walk arguments");
    Reader reader;
    for (int i = 0; i < hops; ++i) {
        int64 x[16];
        reader.load(ref, X1, x);
        if (!x[0]) {
            if (!i && (route > 0 || (route == 0 && !x[4]))) {
                reader.close();
                PG_RETURN_NULL();
            }
            Frame f;
            reader.sparse(ref, x, f);
            if (f.count()) ref = peerRef(f.pairAt(0)[0]);
            else if (x[5] && (i || route==-1)) {
                DenseCursor cursor(reader,ref,DenseCursor::FIRST);
                cursor.visit(x[5]);
                ref = cursor.used ? peerRef(DatumGetInt64(cursor.values[0])) : 0;
                if (cursor.values) pfree(cursor.values);
            } else ref = 0;
        } else if (i || route == -1) {
            ref = peerRef(x[6]);
        } else if (route == 0) {
            ref = reader.word(x[4], XD, 2);
        } else {
            int64 root = x[5];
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

static NeighborCursor* start_neighbors(FunctionCallInfo fcinfo, MemoryContext context)
{
    auto cursor=static_cast<NeighborCursor*>(MemoryContextAllocZero(context,sizeof(NeighborCursor)));
    Reader reader;
    cursor->start(reader,PG_GETARG_INT64(0),PG_GETARG_INT32(1),PG_GETARG_INT32(2),
                  PG_GETARG_INT64(3),PG_GETARG_INT64(4));
    reader.close();
    return cursor;
}

static Datum nextNeighbor(FunctionCallInfo fcinfo,bool record)
{
    auto* result=reinterpret_cast<ReturnSetInfo*>(fcinfo->resultinfo);
    if (!result || result->type!=T_ReturnSetInfo || !(result->allowedModes & SFRM_ValuePerCall))
        elog(ERROR,"pgadj: neighbors requires a set-valued context");
    if (!fcinfo->flinfo->fn_extra) {
        FuncCallContext* ctx=init_MultiFuncCall(fcinfo);
        if (record) {
            if (!result->expectedDesc || result->expectedDesc->natts!=4)
                elog(ERROR,"pgadj: invalid neighbor output descriptor");
            ctx->tuple_desc=BlessTupleDesc(result->expectedDesc);
        }
        ctx->user_fctx=start_neighbors(fcinfo,ctx->multi_call_memory_ctx);
    }
    FuncCallContext* ctx=per_MultiFuncCall(fcinfo);
    auto cursor=static_cast<NeighborCursor*>(ctx->user_fctx);
    Reader reader;
    int64 row[4];
    bool more=cursor->next(reader,row);
    reader.close();
    if (!more) {
        end_MultiFuncCall(fcinfo,ctx);
        result->isDone=ExprEndResult;
        PG_RETURN_NULL();
    }
    ++ctx->call_cntr;
    result->isDone=ExprMultipleResult;
    Datum data[4];
    for (int i=0; i<4; ++i) data[i]=Int64GetDatum(row[i]);
    if (record) {
        data[2]=Int32GetDatum(int32(row[2]));
        data[3]=Int32GetDatum(int32(row[3]));
        bool missing[4]={};
        auto tuple=heap_form_tuple(ctx->tuple_desc,data,missing);
        PG_RETURN_DATUM(heap_copy_tuple_as_datum(tuple,ctx->tuple_desc));
    }
    PG_RETURN_ARRAYTYPE_P(construct_array(data,4,INT8_TYPE,sizeof(int64),true,'d'));
}

extern "C" Datum p2_neighbors(PG_FUNCTION_ARGS) { return nextNeighbor(fcinfo,false); }
#include "engine/entries.h"

extern "C" Datum p2_profile(PG_FUNCTION_ARGS)
{
    auto cursor=start_neighbors(fcinfo,CurrentMemoryContext);
    int64 row[4];
    Reader reader;
    while (cursor->next(reader,row)) {}
    reader.close();
    Datum data[10];
    for (int i=0; i<10; ++i) data[i]=Int64GetDatum(cursor->stats[i]);
    pfree(cursor);
    PG_RETURN_ARRAYTYPE_P(construct_array(data,10,INT8_TYPE,sizeof(int64),true,'d'));
}
#include "properties.h"
#include "gateway.h"

#ifdef PGADJ_GRAPH_PLAN
#include "graph_reader.h"

struct GraphReader {
    NeighborCursor cursor;
};

GraphReader* newGraphReader()
{
    return static_cast<GraphReader*>(palloc0(sizeof(GraphReader)));
}

void startGraphReader(GraphReader* graph, const Datum args[5])
{
    Reader r;
    graph->cursor = NeighborCursor{};
    graph->cursor.start(r, DatumGetInt64(args[0]), DatumGetInt32(args[1]),
                        DatumGetInt32(args[2]), DatumGetInt64(args[3]), DatumGetInt64(args[4]));
    r.close();
}

bool nextGraphReader(GraphReader* graph, int64 result[4])
{
    Reader r;
    bool ok = graph->cursor.next(r, result);
    r.close();
    return ok;
}

// Same order as pgadj_p0.scan_profile(). Height is a high-water mark.
void addGraphStats(const GraphReader* graph, int64 totals[10])
{
    for (int i = 0; i < 10; ++i) {
        int64 value = graph->cursor.stats[i];
        if (i == 8) totals[i] = Max(totals[i], value);
        else totals[i] += value;
    }
}
#endif

#ifdef PGADJ_GRAPH_PLAN
// Rebind mutable inputs in a scan context. The prepared expression owns no
// cursor, resolved constant, catalog name, reference or snapshot.
void *startGraphMatch(const MatchProgram *pattern,TupleDesc desc,Datum graph,Datum params)
{
    auto p=(MatchProgram*)palloc(sizeof(MatchProgram));
    *p=*pattern;
    for (int i=0;i<p->nslots;i++) {
        auto f=(GraphPlan*)palloc(sizeof(GraphPlan));
        *f=*p->slots[i].fields;
        p->slots[i].fields=f;
    }
    auto scan=(MatchScan*)palloc0(sizeof(MatchScan));
    scan->start(p,desc,graph,params);
    return scan;
}

void closeGraphMatch(void *ptr)
{
    if (ptr) static_cast<MatchScan*>(ptr)->close();
}

bool pullGraphMatch(void *ptr,Datum *values,bool *missing,MatchMetrics *metrics)
{
    auto scan=(MatchScan*)ptr;
    Row *r=scan->next();
    *metrics=scan->stats;
    if (!r) return false;
    int n=scan->p->visible;
    memcpy(values,r->data,n*sizeof(Datum));
    memcpy(missing,r->missing,n*sizeof(bool));
    return true;
}
#endif
