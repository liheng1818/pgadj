// One physical cursor per active expansion, never one per result. Keep the
// fixed Dense stack allocated across siblings, reset only live state.
struct ArcStream {
    NeighborCursor *cursor;
    int type, direction;

    void open(Reader &r,const MatchStep &step,const SlotData &rel,
              int64 from,int64 into,MatchMetrics &stats) {
        if (!cursor) cursor=(NeighborCursor*)palloc0(sizeof(NeighborCursor));
        cursor->depth=cursor->sparsePos=0;
        cursor->sparse.w[3]=0;
        memset(cursor->stats,0,sizeof(cursor->stats));
        ++stats.expansions;
        int type=rel.ntypes==1 ? rel.types[0] : -1;
        bool empty=rel.native->p.ntypes && !rel.ntypes;
        cursor->start(r,from,type,step.direction,into,empty ? 0 : -1);
    }

    bool next(Reader &r,const SlotData &rel,int64 &peer,int64 &edge,MatchMetrics &stats) {
        int64 arc[4];
        for (;;) {
            int64 before=cursor->stats[1];
            bool found=cursor->next(r,arc);
            stats.arcs+=cursor->stats[1]-before;
            if (!found) return false;
            if (rel.ntypes>1) {
                int i=0;
                while (i<rel.ntypes && rel.types[i]!=arc[2]) ++i;
                if (i==rel.ntypes) continue;
            }
            type=int(arc[2]);
            direction=int(arc[3]);
            peer=arc[0];
            edge=arc[1];  // sign normalized by NeighborCursor for both directions
            return true;
        }
    }
};
