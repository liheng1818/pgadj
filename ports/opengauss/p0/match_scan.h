// Execution-only state. No physical address or resolved parameter is cached
// in a prepared plan. Each scan owns its bound state.

namespace {
struct SlotData {
    Native *native;
    int ntypes, types[MAX_TYPES];
};
#include "match_expand.h"

#include "engine/refs.h"
struct StartNodes {
    int64 *refs;
    uint32 size, pos;

    uint32 capacity;
    void push(int64 ref) {
        if (size==capacity) {
            if (capacity>=1U<<26) elog(ERROR,"pgadj: too many start nodes");
            capacity=capacity ? capacity*2 : 64;
            refs=(int64*)(refs ? repalloc(refs,capacity*sizeof(int64)) : palloc(capacity*sizeof(int64)));
        }
        refs[size++]=ref;
    }

    // A fixed first edge with an indexed predicate may supply candidate
    // owners. Never use that scan to traverse a hop or deduplicate paths.
    bool edgeSeeds(const MatchProgram &p,MatchMetrics &stats) {
        if (!p.nsteps || p.steps[0].search!=GM_FIXED || !p.steps[0].direction) return false;
        auto &step=p.steps[0];
        auto g=p.slots[step.edge].fields;
        if (!g->ntests) return false;
        auto rel=graphRelation("edge");
        Filter filter={};
        filter.bind(rel,*g);
        IndexAccess path={};
        bool ok=path.start(rel,filter);
        if (ok) {
            int att=graphAtt(rel,step.direction>0 ? "src" : "dst",INT8OID);
            RefSet seen={};
            ++stats.edgeSeeks;
            while (auto row=path.next()) {
                CHECK_FOR_INTERRUPTS();
                int64 ref=DatumGetInt64(required(rel,row,att));
                if (seen.add(ref)) push(ref);
            }
            if (seen.keys) pfree(seen.keys);
            path.close();
        }
        relation_close(rel,AccessShareLock);
        return ok;
    }

    void open(Native &n,const MatchProgram &p,MatchMetrics &stats) {
        auto r=graphRelation("person");
        int ref=graphAtt(r,"x1ref",INT8OID);
        Filter filter={};
        filter.bind(r,n.p);
        if (!filter.empty) {
            IndexAccess path={};

            MemoryContext owner=CurrentMemoryContext;
            auto scratch=AllocSetContextCreate(owner,"pgadj predicate",ALLOCSET_DEFAULT_SIZES);
            auto emit=[&](UHeapTuple row) {
                MemoryContextSwitchTo(scratch);
                bool keep=filter.accepts(r,row);
                MemoryContextSwitchTo(owner);
                MemoryContextReset(scratch);
                if (!keep) return;
                push(DatumGetInt64(required(r,row,ref)));
            };
            if (path.start(r,filter)) {
                ++stats.seeks;
                while (auto row=path.next()) { CHECK_FOR_INTERRUPTS(); emit(row); }
                path.close();
            } else if (filter.count || filter.nlabels || !edgeSeeds(p,stats)) {
                ++stats.scans;
                visitRows(r,emit);
            }
            MemoryContextDelete(scratch);
        }
        relation_close(r,AccessShareLock);
    }
    bool next(int64 &ref) {
        if (pos>=size) return false;
        ref=refs[pos++];
        return true;
    }
};

#include "match_walk.h"
#include "match_frontier.h"
#include "match_trace.h"
#include "engine/projection.h"
#include "match_batch.h"
#include "match_demand.h"
#include "match_upper.h"

struct MatchScan {
    MatchProgram *p;
    MatchWalk walk;
    MatchDemand demand;
    Frontier frontier;
    SlotData data[GM_SLOTS];
    StartNodes seeds;
    TupleDesc desc;
    Result output;
    MatchMetrics stats;
    int64 values[GM_SLOTS];

    bool candidate(Reader &reader) {
        return p->nsteps && p->steps[0].search==GM_BFS
            ? frontier.next(reader,*p,seeds,data,values,stats)
            : walk.next(reader,*p,seeds,data,values,stats);
    }

    void setup(Datum graph,Datum params) {
        batch->base=graphMapping(graph,true).vertex;
        if (desc->natts!=p->visible) elog(ERROR,"pgadj: wrong number of graph columns");
        for (int i=0;i<p->nslots;i++) {
            GraphPlan &g=*p->slots[i].fields;
            for (int k=0;k<g.nlabels[0];k++)
                if (!strcmp(batch->base,g.labels[0][k])) g.labels[0][k]=nullptr;
            if (i==p->anchor) { g.limit=p->limit; g.filter=p->skip; }
            if (g.ntests || g.limit.set || g.filter.set) resolve_parameters(g,params);
            if (i==p->anchor) {
                p->limit=g.limit;
                p->skip=g.filter;
                if (p->skip.literal<0) elog(ERROR,"pgadj: negative SKIP");
            }
            Native *n=new (palloc0(sizeof(Native))) Native{g,desc,output};
            data[i].native=n;
            n->metadata();
        }
        bool types=false;
        for (int j=0;j<p->nsteps;j++)
            types |= p->slots[p->steps[j].edge].fields->ntypes!=0;
        if (types) {
            visitTypes([&](const char *name,int id) {
                for (int k=0;k<p->nsteps;k++) {
                    SlotData &d=data[p->steps[k].edge];
                    GraphPlan &g=d.native->p;
                    for (int t=0;t<g.ntypes;t++) if (!strcmp(name,g.types[t])) {
                        d.types[d.ntypes++]=id;
                        break;
                    }
                }
            });
        }
        if (!p->limit.set || p->limit.literal) seeds.open(*data[p->anchor].native,*p,stats);
        stats.starts=seeds.size;
    }
    #include "match_stream.h"
};
}
