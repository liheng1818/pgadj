// Included inside p0.cpp's private namespace. Store tag 3 covers both the
// old fixed benchmark (nonnegative word 0) and mutable Dense (negative).
constexpr int DIR = -1, GROUP = -2, SHARD = -3, BRANCH = -4;
constexpr int TREE = -5, LEAF = -6, INTERNAL = -7, FANOUT = 40;
constexpr int DHEAD = 8, PAIRS = 60, BUCKETS = 64;

int bucket(int64 edge_ref)
{
    if (edge_ref <= 0) elog(ERROR, "pgadj: expected a positive EdgeRef");
    // Stable integer finalizer. Incoming and outgoing sides use the same key.
    uint64 z = uint64(edge_ref);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return int((z ^ (z >> 31)) & (BUCKETS - 1));
}

struct DenseBlock {
    int64 w[128];
    int tag() const { return int(w[0]); }
    int type() const { return int(w[2]); }
    int size() const { return int(w[3]); }
    int64 a(int i) const { return w[DHEAD + 2*i]; }
    int64 b(int i) const { return w[DHEAD + 2*i + 1]; }
    int64 shard(int i) const { return w[DHEAD+i]; }
    bool first(int index) const
    {
        for (int j=0; j<index; ++j)
            if (shard(j)==shard(index)) return false;
        return true;
    }
    int64 child(int i) const { return w[DHEAD+3*i+2]; }
    int key(int i) const { return tag()==BRANCH ? int(a(i)) : int(uint64(a(i)) >> STORE_SHIFT); }
    int64 group(int i) const { return (int64(Dense) << STORE_SHIFT) | (uint64(a(i)) & TID_MASK); }

    void read(Reader& reader, int64 ref, int64 owner)
    {
        reader.load(ref, Dense, w);
        if (w[1] != owner || w[0] < INTERNAL || w[0] > DIR || w[3] < 0 ||
            w[3] > (tag()==GROUP ? BUCKETS : tag()==TREE ? INT_MAX :
                    tag()==INTERNAL ? FANOUT : PAIRS) ||
            ((tag()==GROUP || tag()==SHARD || tag()<=TREE) && (w[2] < 0 || w[2] > 65535)) ||
            ((tag()==GROUP || tag()==LEAF || tag()==INTERNAL || tag()==TREE) && !size()) ||
            ((tag()==DIR || tag()==BRANCH) && !size()))
            elog(ERROR, "pgadj: corrupt Dense block or owner");
    }
    // Branch keys are inclusive upper bounds. Never split one type across leaves.
    int lower(int t) const
    {
        int lo=0, hi=size();
        while (lo < hi) {
            int mid = (lo+hi)/2;
            if (key(mid) < t) lo=mid+1;
            else hi=mid;
        }
        return lo;
    }
};

// Only directory entries with a zero EID are group pointers. A compact type
// has ordinary (packed peer, signed EID) pairs right in the directory leaf.
struct DenseCursor {
    Reader& reader;
    int64 owner;
    int filter, direction;
    enum Mode { ARCS, FIRST, REFS, DIRECTORY, PAGES, COUNTS, GROUP_REFS };
    Mode mode;
    bool refs() const { return mode==REFS || mode==GROUP_REFS; }
    bool foundType = false;
    Datum* values = nullptr;
    int used = 0, allocated = 0;
    int64 counts[3] = {};
    DenseCursor(Reader& r, int64 x, Mode m, int t=-1, int dir=0)
        : reader(r), owner(x), filter(t), direction(dir), mode(m)
    {
        if (t < -1 || t > 65535 || dir < -1 || dir > 1)
            elog(ERROR, "pgadj: invalid type or direction");
    }

    void append(int64 v)
    {
        if (used == allocated) {
            if (allocated >= (1<<25)) elog(ERROR,"pgadj: result too large");
            allocated = allocated ? allocated*2 : 64;
            values = static_cast<Datum*>(values ? repalloc(values, allocated*sizeof(Datum))
                                                : palloc(allocated*sizeof(Datum)));
        }
        values[used++] = Int64GetDatum(v);
    }
    ArrayType* array()
    {
        return used ? construct_array(values, used, INT8_TYPE, sizeof(int64), true, 'd')
                    : construct_empty_array(INT8_TYPE);
    }
    bool done() const { return mode==FIRST && used; }
    void arc(int64 peer, int64 edge_ref)
    {
        if (!peer || !edge_ref) elog(ERROR,"pgadj: empty live adjacency");
        if (filter >= 0 && int(uint64(peer) >> STORE_SHIFT) != filter) return;
        bool loop = peerRef(peer)==owner;
        if (mode==COUNTS) {
            ++counts[loop ? 2 : (edge_ref>0 ? 0 : 1)];
            return;
        }
        if (!loop && direction && (edge_ref>0 ? 1 : -1)!=direction) return;
        append(peer);
        append(edge_ref);
    }
    void sparse(const Frame& f)
    {
        for (int i=0; i<f.count() && !done(); ++i)
            arc(f.w[HEADER+2*i], f.w[HEADER+2*i+1]);
    }

    // Returns zero for a sparse type, -1 for a compact directory entry,
    // or a stable physical shard reference. No scan of the other shards.
    int64 route(int64 root, int t, int index, int purpose=0)
    {
        bool requireGroup = false;
        for (int level=0; root && level<8; ++level) {
            DenseBlock block;
            block.read(reader,root,owner);
            if (block.tag()==GROUP) {
                if (block.type()!=t) {
                    if (level) elog(ERROR,"pgadj: wrong Dense type");
                    return 0;
                }
                int64 ref=block.shard(index);
                if (kind(ref)!=Dense)
                    elog(ERROR,"pgadj: invalid shard routing");
                position(ref);
                if (purpose==1) return root;
                // A full shard with aliased buckets requires a layout lock
                // to split. Probe under one snapshot; never upgrade in place.
                if (purpose==2 && block.size()<BUCKETS) {
                    for (int k=0; k<BUCKETS; ++k) {
                        if (k!=index && block.shard(k)==ref) {
                            DenseBlock head;
                            head.read(reader,ref,owner);
                            if (head.size()>=PAIRS) return 0;
                            break;
                        }
                    }
                }
                return ref;
            }
            if (requireGroup || (block.tag()!=BRANCH && block.tag()!=DIR))
                elog(ERROR,"pgadj: invalid Dense directory");
            int i = block.lower(t);
            if (i==block.size()) return 0;
            if (block.tag()==BRANCH) root=block.b(i);
            else {
                if (block.key(i)!=t) return 0;
                if (block.b(i)) return -1;
                root=block.group(i);
                requireGroup=true;
            }
            if (!root) elog(ERROR,"pgadj: missing directory child");
        }
        if (root) elog(ERROR,"pgadj: excessive directory depth");
        return 0;
    }

    // Internal records store (inclusive high packed peer, signed EID,
    // child reference) triples. Only leaves hold live adjacency.
    void tree(int64 ref, int t, int ordinal, int depth=0)
    {
        if (depth>=12) elog(ERROR,"pgadj: excessive Dense tree depth");
        DenseBlock node;
        node.read(reader,ref,owner);
        if (node.type()!=t || node.w[4]!=ordinal ||
            (node.tag()!=LEAF && node.tag()!=INTERNAL))
            elog(ERROR,"pgadj: wrong Dense subtree");
        if (refs()) append(ref);
        for (int i=0;i<node.size() && !done();++i) {
            if (node.tag()==INTERNAL) tree(node.child(i),t,ordinal,depth+1);
            else if (!refs()) arc(node.a(i),node.b(i));
        }
    }

    void scanShard(int64 ref, int t=-1, int ordinal=-1)
    {
        DenseBlock head;
        head.read(reader,ref,owner);
        if ((head.tag()!=SHARD && head.tag()!=TREE) || (t>=0 && head.type()!=t)
            || (ordinal>=0 && head.w[4]!=ordinal) || head.w[4]<0 || head.w[4]>=BUCKETS)
            elog(ERROR,"pgadj: wrong Dense shard");
        for (int k=5; k<=7; ++k)
            if (head.w[k]<0 || head.w[k]>head.size())
                elog(ERROR,"pgadj: invalid Dense count");
        if (head.w[5]+head.w[6]+head.w[7]!=head.size())
            elog(ERROR,"pgadj: inconsistent Dense counts");
        if (refs()) append(ref);
        if (mode==COUNTS) {
            for (int k=0; k<3; ++k) counts[k]+=head.w[5+k];
        } else if (head.tag()==TREE) {
            tree(head.w[DHEAD],head.type(),int(head.w[4]));
        } else if (!refs()) {
            for (int i=0;i<head.size() && !done();++i) arc(head.a(i),head.b(i));
        }
    }

    void visit(int64 ref, int depth=0, int expectedType=-1)
    {
        if (depth>=8) elog(ERROR,"pgadj: excessive directory depth");
        DenseBlock b;
        b.read(reader,ref,owner);
        if (mode==REFS) append(ref);
        if (b.tag()==GROUP) {
            if ((depth && expectedType<0) || (expectedType>=0 && b.type()!=expectedType))
                elog(ERROR,"pgadj: invalid Dense group");
            if (mode==PAGES) return;
            if (mode==DIRECTORY) {
                append(int64((uint64(b.type())<<STORE_SHIFT) | (uint64(ref)&TID_MASK)));
                append(0);
                return;
            }
            if (filter>=0 && b.type()!=filter) return;
            if (mode==GROUP_REFS) append(ref);
            foundType = true;
            // Each physical shard is named by its lowest bucket. Aliases
            // no longer follow a common modulus after a partial split.
            int seen=0;
            for (int j=0; j<BUCKETS && !done(); ++j) {
                if (!b.first(j)) continue;
                ++seen;
                scanShard(b.shard(j),b.type(),j);
            }
            if (!done() && seen!=b.size()) elog(ERROR,"pgadj: bad shard fanout");
            return;
        }
        if (expectedType>=0 || (b.tag()!=BRANCH && b.tag()!=DIR))
            elog(ERROR,"pgadj: invalid Dense path");
        if (mode==PAGES) append(ref);
        for (int i=filter<0 ? 0 : b.lower(filter); i<b.size() && !done(); ++i) {
            if (b.tag()==BRANCH) {
                visit(b.b(i),depth+1);
                if (filter>=0) break;
            } else {
                if (filter>=0 && b.key(i)!=filter) break;
                if (mode==PAGES) continue;
                foundType = true;
                if (mode==DIRECTORY) { append(b.a(i)); append(b.b(i)); }
                else if (!b.b(i)) visit(b.group(i),depth+1,b.key(i));
                else if (!refs()) arc(b.a(i),b.b(i));
            }
        }
    }
};
