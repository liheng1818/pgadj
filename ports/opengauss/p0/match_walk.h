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
            if (s.search!=GM_FIXED) elog(ERROR,"pgadj: expected fixed step");
            if (!f.tested) {
                f.tested=true;
                if (f.depth==1 && (!s.into || f.node==values[s.to])) {
                    values[s.to]=f.node;
                    values[s.edge]=f.incoming;
                    if (f.step+1==p.nsteps) return true;
                    int next=f.step+1;
                    push(next,0,values[p.steps[next].from],0);
                    continue;
                }
            }
            if (f.depth==1) { --used; continue; }
            if (!f.opened) {
                f.arcs.open(reader,s,data[s.edge],f.node,s.into ? values[s.to] : 0,stats);
                f.opened=true;
            }
            int64 peer,edge;
            if (!f.arcs.next(reader,data[s.edge],peer,edge,stats)) { --used; continue; }
            push(f.step,1,peer,edge);
        }
    }
};
