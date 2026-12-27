// Iterative form of src/cypher/gx_match.inc:gsegment. Each frame owns
// one segment prefix. Resuming a parent restores its cursor and history.
struct WalkFrame {
    ArcStream arcs;
    int step, depth;
    int64 node, incoming;
    bool tested, opened;
};
struct MatchWalk {
    WalkFrame *stack;
    int capacity, used;
    uint32 ticks;
    int edgeType[GM_SLOTS], edgeDir[GM_SLOTS];
    void push(int step,int depth,int64 node,int64 edge) {
        if (used==capacity) {
            if (capacity>=(1<<22)) elog(ERROR,"pgadj: traversal stack exceeds memory budget");
            int n=capacity ? 2*capacity : 8;
            stack=(WalkFrame*)(stack ? repalloc(stack,n*sizeof(WalkFrame)) : palloc(n*sizeof(WalkFrame)));
            memset(stack+capacity,0,(n-capacity)*sizeof(WalkFrame));
            capacity=n;
        }
        WalkFrame &f=stack[used++];
        f.step=step;
        f.depth=depth;
        f.node=node;
        f.incoming=edge;
        f.tested=f.opened=false;
    }

    // GUsed is scoped to this MATCH, including earlier segments and arms.
    // EdgeRef routing bits do not identify a second relationship.
    bool contains(int64 edge) const {
        for (int i=used-1;i>=0;i--)
            if (stack[i].incoming && !((edge^stack[i].incoming)&TID_MASK)) return true;
        return false;
    }
    bool next(Reader &reader,const MatchProgram &p,StartNodes &seeds,
              const SlotData *data,int64 *values,MatchMetrics &stats) {
        for (;;) {
            if (!(++ticks & 1023) && InterruptPending) ProcessInterrupts();
            if (!used) {
                if (!seeds.next(values[p.anchor])) return false;
                if (!p.nsteps) return true;
                push(0,0,values[p.anchor],0);
            }
            WalkFrame &f=stack[used-1];
            const MatchStep &s=p.steps[f.step];
            auto &counters=stats.steps[f.step];
            // A bound peer constrains yields, not intermediate vertices.
            // A valid short prefix can be extended after its consumer resumes.
            if (!f.tested) {
                f.tested=true;
                if (f.depth>=s.lo && (!s.into || f.node==values[s.to])) {
                    ++counters.yields;
                    values[s.to]=f.node;
                    values[s.edge]=s.search==GM_FIXED ? f.incoming : f.depth;
                    if (p.slots[0].kind==GM_PATH)
                        values[0]=used-f.step-1;  // exclude one root frame per segment
                    if (f.step+1==p.nsteps) return true;
                    int next=f.step+1;
                    push(next,0,values[p.steps[next].from],0);
                    continue;
                }
            }
            if (f.depth==s.hi) { --used; continue; }
            if (!f.opened) {
                f.arcs.open(reader,s,data[s.edge],f.node,s.into && f.depth+1==s.hi ? values[s.to] : 0,stats);
                ++counters.opens;
                f.opened=true;
            }
            int64 peer,edge;
            int64 before=stats.arcs;
            bool found=f.arcs.next(reader,data[s.edge],peer,edge,stats);
            counters.examined+=stats.arcs-before;
            if (!found) { --used; continue; }
            if (contains(edge)) { ++counters.repeated; ++stats.rejected; continue; }
            stats.maxDepth=Max(stats.maxDepth,int64(used-f.step));
            if (s.search==GM_FIXED) {
                edgeType[s.edge]=f.arcs.type;
                edgeDir[s.edge]=f.arcs.direction;
            }
            push(f.step,f.depth+1,peer,edge);
        }
    }
};
