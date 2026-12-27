// Bounded value-per-call traversal. The SRF keeps private record images
// only, never a pin, relation handle, tuple pointer or advisory lock.
struct NeighborCursor {
    struct Level {
        DenseBlock block;
        int pos;
        int height;
    };
    Level path[24];  // directory + group + head + up to 12 local tree levels
    Frame sparse;
    int depth, sparsePos, type, direction;
    int64 owner, peer, root, remaining;
    int64 stats[10];  // results, candidates, XD, dir, group, heads, internal, leaves, height, pruned

    void start(Reader& reader, int64 x, int t, int dir, int64 target, int64 limit)
    {
        if (t < -1 || t>65535 || dir < -1 || dir>1 || limit < -1 || (target && kind(target)!=X1))
            elog(ERROR,"pgadj: invalid traversal filter");
        if (target) position(target);
        owner=x;
        peer=target;
        type=t;
        direction=dir;
        remaining=limit;
        int64 row[16];
        reader.load(owner,X1,row);
        if (row[0]) elog(ERROR,"pgadj: expected a mutable owner");
        root=row[5];
        if (!limit) return;
        if (type>=0 && root) {
            DenseCursor probe(reader,owner,DenseCursor::ARCS);
            // Only testing whether this type has a directory entry.
            if (probe.route(root,type,0)) return;
            root=0;
        }
        reader.sparse(owner,row,sparse);
        stats[2]=row[4] ? 1 : 0;
    }

    // Check inclusive peer/direction fences. Adjacent children can
    // contain parallel edges to the same peer, so keep both on equality.
    bool possible(const DenseBlock& b, int i) const
    {
        if (!peer && !direction) return true;
        auto rank = [&](int k) {
            int off=DHEAD+3*k;
            int64 p=peerRef(b.w[off]);
            int dir=p==owner ? 1 : (b.w[off+1]>0 ? 0 : 2);
            return (uint64(dir)<<48) | (uint64(p)&TID_MASK);
        };
        uint64 lo = i ? rank(i-1) : 0, hi=rank(i);
        for (int d=0; d<=2; ++d) {
            if ((direction>0 && d==2) || (direction<0 && d==0)) continue;
            if (peer && ((d==1)!=(peer==owner))) continue;
            uint64 first=(uint64(d)<<48) | (peer ? uint64(peer)&TID_MASK : 0);
            uint64 last=peer ? first : first|TID_MASK;
            if (first<=hi && last>=lo) return true;
        }
        return false;
    }

    void push(Reader& reader, int64 ref, int expected, int t=-1, int slot=-1, int height=0)
    {
        if (depth>=24 || height>12) elog(ERROR,"pgadj: excessive traversal depth");
        Level& level=path[depth++];
        DenseBlock& b=level.block;
        b.read(reader,ref,owner);
        int tag=b.tag();
        if ((expected==0 && tag!=DIR && tag!=BRANCH && tag!=GROUP) ||
            (expected==DIR && tag!=DIR && tag!=BRANCH) ||
            (expected==GROUP && tag!=GROUP) ||
            (expected==SHARD && tag!=TREE && tag!=SHARD) ||
            (expected==LEAF && tag!=LEAF && tag!=INTERNAL) ||
            (t>=0 && b.type()!=t) || (slot>=0 && b.w[4]!=slot))
            elog(ERROR,"pgadj: invalid traversal child");
        level.pos=(type>=0 && (tag==DIR || tag==BRANCH)) ? b.lower(type) : 0;
        level.height=height;
        ++stats[tag==DIR || tag==BRANCH ? 3 : tag==GROUP ? 4 :
                tag==INTERNAL ? 6 : tag==LEAF ? 7 : 5];
        if (height>stats[8]) stats[8]=height;
    }

    bool next(Reader& reader, int64* result)
    {
        while (remaining!=0) {
            int64 packed, signedId;
            if (sparsePos<sparse.count()) {
                int64* pair=sparse.pairAt(sparsePos++);
                packed=pair[0];
                signedId=pair[1];
            } else {
                if (!depth) {
                    if (!root) return false;
                    push(reader,root,0);
                    root=0;
                }
                Level& level=path[depth-1];
                DenseBlock& b=level.block;
                int tag=b.tag(), i=level.pos++;
                int size=tag==GROUP ? BUCKETS : tag==TREE ? 1 : b.size();
                if (i>=size) { --depth; continue; }
                if (tag==BRANCH) {
                    if (type>=0) level.pos=size;
                    push(reader,b.b(i),DIR);
                    continue;
                }
                if (tag==DIR) {
                    if (type>=0 && b.key(i)!=type) { --depth; continue; }
                    if (!b.b(i)) { push(reader,b.group(i),GROUP,b.key(i)); continue; }
                }
                if (tag==GROUP) {
                    if (type>=0 && b.type()!=type) { --depth; continue; }
                    if (b.first(i)) push(reader,b.shard(i),SHARD,b.type(),i);
                    continue;
                }
                if (tag==TREE) {
                    push(reader,b.w[DHEAD],LEAF,b.type(),int(b.w[4]),1);
                    continue;
                }
                if (tag==INTERNAL) {
                    if (possible(b,i))
                        push(reader,b.child(i),LEAF,b.type(),int(b.w[4]),level.height+1);
                    else ++stats[9];
                    continue;
                }
                packed=b.a(i);
                signedId=b.b(i);
            }
            ++stats[1];
            if (!signedId || !packed || signedId==INT64_MIN) elog(ERROR,"pgadj: bad adjacency");
            int t=int(uint64(packed)>>48);
            if (type>=0 && type!=t) continue;
            int64 p=peerRef(packed);
            int dir=p==owner ? 0 : (signedId>0 ? 1 : -1);
            if ((peer && peer!=p) || (dir && direction && dir!=direction)) continue;
            result[0]=p;
            result[1]=signedId>0 ? signedId : -signedId;
            result[2]=t;
            result[3]=dir;
            ++stats[0];
            if (remaining>0) --remaining;
            return true;
        }
        return false;
    }
};
