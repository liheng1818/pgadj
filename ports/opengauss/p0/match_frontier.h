// As in gx_reachset, track physical references, not business keys or dense
// VID ordinals. An empty entry is safe because X1Ref zero is never valid.
struct RefSet {
    int64 *keys;
    unsigned count, capacity;
    void reset() {
        if (count) memset(keys,0,capacity*sizeof(*keys));
        count=0;
    }
    static uint64 hash(uint64 x) {
        x^=x>>33;
        x*=UINT64_C(0xff51afd7ed558ccd);
        return x^(x>>33);
    }
    bool add(int64 x) {
        if (count*2>=capacity) {
            if (capacity>=(1U<<25)) elog(ERROR,"pgadj: visited set exceeds allocation limit");
            unsigned old=capacity;
            int64 *prev=keys;
            capacity=old ? old*2 : 256;
            keys=(int64*)palloc0(capacity*sizeof(*keys));
            count=0;
            for (unsigned i=0;i<old;i++) if (prev[i]) add(prev[i]);
            if (prev) pfree(prev);
        }
        unsigned i=hash(x)&(capacity-1);
        while (keys[i]) {
            if (keys[i]==x) return false;
            i=(i+1)&(capacity-1);
        }
        keys[i]=x;
        count++;
        return true;
    }
};

struct Frontier {
    struct Item { int64 ref; int depth; };
    Item *queue;
    unsigned capacity, head, tail;
    RefSet visited;
    ArcStream arcs;
    bool open, returnedRoot;

    void enqueue(int64 ref,int depth) {
        if (tail==capacity) {
            if (capacity>=(1U<<25)) elog(ERROR,"pgadj: frontier exceeds allocation limit");
            capacity=capacity ? capacity*2 : 128;
            queue=(Item*)(queue ? repalloc(queue,capacity*sizeof(Item)) : palloc(capacity*sizeof(Item)));
        }
        queue[tail++]={ref,depth};
    }

    bool next(Reader &r,const MatchProgram &p,StartNodes &seeds,const SlotData *data,
              int64 *values,MatchMetrics &stats) {
        const MatchStep &s=p.steps[0];
        int64 &root=values[p.anchor];
        for (;;) {
            if (head==tail) {
                if (!seeds.next(root)) return false;
                head=tail=0;
                visited.reset();
                visited.add(root);
                if (s.hi) enqueue(root,0);
                returnedRoot=s.lo==0;
                if (returnedRoot) { values[s.to]=root; return true; }
                continue;
            }
            Item current=queue[head];
            if (!open) {
                arcs.open(r,s,data[s.edge],current.ref,0,stats);
                open=true;
            }
            int64 peer,edge;
            if (!arcs.next(r,data[s.edge],peer,edge,stats)) { ++head; open=false; continue; }
            if (!(++stats.visits&1023) && InterruptPending) ProcessInterrupts();
            int depth=current.depth+1;
            stats.maxDepth=Max(stats.maxDepth,int64(depth));
            // A directed cycle may return the source at positive length.
            // Emit it once without adding another root expansion.
            if (peer==root && !returnedRoot) returnedRoot=true;
            else if (!visited.add(peer)) { ++stats.duplicate; continue; }
            else if (depth<s.hi) enqueue(peer,depth);
            values[s.to]=peer;
            return true;
        }
    }
};
