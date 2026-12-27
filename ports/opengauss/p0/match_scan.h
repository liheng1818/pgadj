// Execution-only state. No physical address or resolved parameter is cached
// in a prepared plan. This file is compiled with the small Lite reader ABI.
#include "match_api.h"
#include <new>

extern THR_LOCAL volatile bool InterruptPending;
extern void ProcessInterrupts();
extern Datum jsonb_out(PG_FUNCTION_ARGS);
extern Datum jsonb_in(PG_FUNCTION_ARGS);
extern Oid get_array_type(Oid);
extern void get_typlenbyvalalign(Oid,int16*,bool*,char*);

namespace {
struct SlotData {
    Native *native;
    int ntypes, types[MAX_TYPES];
};
#include "match_expand.h"

struct StartNodes {
    int64 *refs;
    uint32 size, pos;

    // Use ordinary typed predicates so that the host can choose the actual
    // access path (including UBTree). Never assume property uniqueness.
    void open(Native &n) {
        Statement q;
        q.add("SELECT a.x1ref FROM pgadj_p0.person a WHERE true");
        n.constraints(q,SRC);
        q.execute(true);
        size=q.count;
        if (size>0x3fffffffU/sizeof(int64)) elog(ERROR,"pgadj: too many start nodes");
        if (size) refs=(int64*)palloc(sizeof(int64)*size);
        for (uint32 i=0;i<size;i++) refs[i]=q.field(1,i).number;
        q.clear();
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
        Oid type=25;
        Query catalog;
        catalog.run("SELECT vertex_label FROM pgadj_p0.graph_mapping WHERE graph_name=$1",
                    true,1,&type,&graph);
        if (catalog.count!=1) elog(ERROR,"pgadj: unknown graph");
        const char *base=catalog.string(1);
        if (desc->natts!=p->visible) elog(ERROR,"pgadj: wrong number of graph columns");
        for (int i=0;i<p->nslots;i++) {
            GraphPlan &g=*p->slots[i].fields;
            for (int k=0;k<g.nlabels[0];k++)
                if (!strcmp(base,g.labels[0][k])) g.labels[0][k]=nullptr;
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
        catalog.clear();
        bool types=false;
        for (int j=0;j<p->nsteps;j++)
            types |= p->slots[p->steps[j].edge].fields->ntypes!=0;
        if (types) {
            Query ids;
            ids.run("SELECT type_name,type_id::int8 FROM pgadj_p0.relationship_types",true);
            for (uint32 j=0;j<ids.count;j++) {
                const char *name=ids.string(1,j);
                for (int k=0;k<p->nsteps;k++) {
                    SlotData &d=data[p->steps[k].edge];
                    GraphPlan &g=d.native->p;
                    for (int t=0;t<g.ntypes;t++) if (!strcmp(name,g.types[t])) {
                        d.types[d.ntypes++]=ids.field(2,j).number;
                        break;
                    }
                }
            }
            ids.clear();
        }
        if (!p->limit.set || p->limit.literal) seeds.open(*data[p->anchor].native);
        stats.starts=seeds.size;
    }
    #include "match_stream.h"
};
}
