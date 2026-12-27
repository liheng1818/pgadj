// Demand analysis follows gx_demand / gx_late. Both the output cache and
// filter order are private to a single execution and snapshot.
struct MatchDemand {
    int terminal, nfetch, order[GM_SLOTS];
    RefSet endpoints;
    void bind(const MatchProgram &p) {
        // Identity suppression precedes property I/O. SQL DISTINCT on the
        // projected VALUES remains necessary for non-unique properties.
        terminal=p.distinct && !p.aggregate ? p.cols[0].slot : -1;
        if (terminal>=0 && p.slots[terminal].kind!=GM_VERTEX) terminal=-1;
        bool wanted[GM_SLOTS]={};
        for (int j=0;j<p.ncols;j++) {
            const MatchColumn &c=p.cols[j];
            if (c.slot!=terminal) terminal=-1;
            if (c.slot>=0) wanted[c.slot]=true;
        }
        // A rejected prefix must never suppress a qualifying path to the
        // same terminal. Apply selective constraints before pure projections.
        for (int i=0;i<p.nslots;i++) {
            GraphPlan &g=*p.slots[i].fields;
            if (i==p.anchor || (!g.ntests && !g.nlabels[0])) continue;
            if (i!=terminal) terminal=-1;
            order[nfetch++]=i;
            wanted[i]=false;
        }
        for (int i=0;i<p.nslots;i++) if (wanted[i]) order[nfetch++]=i;
    }
    bool keep(const int64 *values,MatchMetrics &stats) {
        if (terminal<0) return true;
        // Bounded optional cache. Eviction only creates extra work upstream
        // of DISTINCT. Never evict the BFS correctness-critical visited set.
        if (endpoints.count>=65536) endpoints.reset();
        if (endpoints.add(values[terminal])) return true;
        ++stats.hits;
        return false;
    }
};
