#pragma once
// An entire batch shares the caller's statement snapshot. The index maps
// many occurrences to one physical tuple and then back to every binding.
enum { MATCH_BATCH=256 };
struct MatchBatch {
    int size, pos;
    int edgeType[GM_SLOTS][MATCH_BATCH], edgeDir[GM_SLOTS][MATCH_BATCH];
    int64 refs[GM_SLOTS][MATCH_BATCH];
    Row rows[MATCH_BATCH];
    Trail trails[MAX_OUTPUTS][MATCH_BATCH];
    bool keep[MATCH_BATCH];

    void add(const MatchProgram &p,const int64 *values,const MatchWalk *walk=nullptr) {
        if (walk) for (int i=0;i<p.nsteps;i++) {
            int e=p.steps[i].edge;
            edgeType[e][size]=walk->edgeType[e];
            edgeDir[e][size]=walk->edgeDir[e];
        }
        for (int i=0;i<p.nslots;i++) refs[i][size]=values[i];
        keep[size++]=true;
    }

    static bool property(const MatchColumn &c) {
        return !c.length && c.slot>=0 && c.field!=SOURCE_KEY &&
               !(c.count && (c.field==SOURCE_OBJECT || c.field==REL_OBJECT));
    }
    void fetch(Reader &reader,const MatchProgram &p,int slot,Native &n,MatchMetrics &stats,bool internal=false) {
        GraphPlan &g=n.p;
        bool edge=p.slots[slot].kind==GM_EDGE;
        bool test=slot!=p.anchor && (g.nlabels[0] || g.ntests);
        int cols[MAX_OUTPUTS],nc=0;
        for (int j=0;j<p.ncols;j++) {
            const MatchColumn &c=p.cols[j];
            if (c.slot!=slot || c.trace) continue;
            if (property(c)) cols[nc++]=j;
            else for (int i=0;i<size;i++) if (keep[i]) {
                int64 v=refs[slot][i];
                if (!c.length && c.field==SOURCE_KEY) v=reader.word(v,X1,2);
                rows[i].data[j]=Int64GetDatum(v);
                rows[i].missing[j]=false;
            }
        }
        if (!(test || nc)) return;
        int64 keys[MATCH_BATCH*2]={};
        int map[MATCH_BATCH],index[MATCH_BATCH*2]={};
        ItemPointerData tids[MATCH_BATCH];
        Datum args[MATCH_BATCH];
        int count=0;
        auto locate=[&](int64 ref) {
            int64 key=edge ? (uint64(ref)&TID_MASK) : ref;
            unsigned k=RefSet::hash(key)%(2*MATCH_BATCH);
            while (keys[k] && keys[k]!=key) k=(k+1)%(2*MATCH_BATCH);
            return k;
        };
        for (int i=0;i<size;i++) if (keep[i]) {
            int64 ref=refs[slot][i];
            int k=map[i]=locate(ref);
            if (keys[k]) { ++stats.hits; continue; }
            keys[k]=edge ? (uint64(ref)&TID_MASK) : ref;
            if (edge) {
                tids[count]=edgePosition(ref);
                args[count]=PointerGetDatum(tids+count);
            } else args[count]=Int64GetDatum(reader.word(ref,X1,2));
            ++count;
        }
        if (!count) return;

        bool entity=false;
        for (int j=0;j<nc;j++) {
            Field f=p.cols[cols[j]].field;
            entity |= f==REL_OBJECT || f==SOURCE_OBJECT;
        }
        Statement q;
        q.add(edge ? (entity ? "SELECT e.pgadj_physical" : "SELECT pgadj_p0.edge_ref(e.ctid)") :
                     "SELECT a.x1ref");
        q.add(",CASE WHEN true");
        if (test) n.constraints(q,edge ? REL : SRC);
        q.add(" THEN 1::int8 ELSE 0::int8 END");
        for (int j=0;j<nc;j++) {
            q.add(",");
            Field f=p.cols[cols[j]].field;
            if (f==REL_OBJECT) n.object(q,REL,true);
            else n.field(q,f);
        }
        const MatchStep *binding=nullptr;
        if (edge && !internal) {
            for (int i=0;i<p.nsteps;i++) if (p.steps[i].edge==slot) binding=p.steps+i;
            if (!binding) elog(ERROR,"pgadj: unbound edge property");
            q.add(",e.src,e.dst,e.rel_type::int8");
        }
        // Keep correlated JSON expressions outside the Ustore array scan.
        // 7.0.0 cannot rewrite a whole-row Var on its bitmap scan path.
        if (entity) q.add(edge ?
            " FROM (SELECT x.*,pgadj_p0.edge_ref(x.ctid) AS pgadj_physical,row_to_json(x) AS pgadj_payload"
            " FROM pgadj_p0.edge x WHERE x.ctid=ANY(" :
            " FROM (SELECT x.* FROM pgadj_p0.person x WHERE x.kid=ANY(");
        else q.add(edge ? " FROM pgadj_p0.edge e WHERE e.ctid=ANY(" :
                          " FROM pgadj_p0.person a WHERE a.kid=ANY(");
        ArrayType *array=edge ? construct_array(args,count,27,sizeof(ItemPointerData),false,'s')
                              : construct_array(args,count,INT8_TYPE,sizeof(int64),true,'d');
        q.bind(edge ? 1010 : 1016,PointerGetDatum(array));
        q.add(")");
        if (entity) q.add(edge ? " OFFSET 0) e" : " OFFSET 0) a");
        q.execute(true);
        ++stats.batches;
        if (edge) stats.edges+=q.count;
        else stats.vertices+=q.count;
        if (q.count!=uint32(count)) elog(ERROR,"pgadj: missing graph property row");
        for (uint32 j=0;j<q.count;j++) {
            int k=locate(q.field(1,j).number);
            if (!keys[k] || index[k]) elog(ERROR,"pgadj: stale graph reference");
            index[k]=j+1;
        }
        for (int i=0;i<size;i++) if (keep[i]) {
            int at=index[map[i]]-1;
            if (at<0) elog(ERROR,"pgadj: unresolved graph reference");
            if (binding) {
                int64 a=refs[binding->from][i], b=refs[binding->to][i];
                bool reverse=edgeDir[slot][i]<0;
                if (q.field(nc+3,at).number!=(reverse ? b : a) ||
                    q.field(nc+4,at).number!=(reverse ? a : b) ||
                    q.field(nc+5,at).number!=edgeType[slot][i])
                    elog(ERROR,"pgadj: edge and adjacency disagree");
            }
            if (!q.field(2,at).number) { keep[i]=false; continue; }
            for (int j=0;j<nc;j++) {
                int col=cols[j];
                auto a=TupleDescAttr(q.table->tupdesc,j+2);
                auto b=col<p.visible ? TupleDescAttr(n.desc,col) : nullptr;
                if (!internal && b && !p.cols[col].count && (a->atttypid!=b->atttypid ||
                    (b->atttypmod>=0 && b->atttypmod!=a->atttypmod)))
                    elog(ERROR,"pgadj: RETURN type mismatch at column %d",col+1);
                Datum d=SPI_getbinval(q.table->vals[at],q.table->tupdesc,j+3,&rows[i].missing[col]);
                if (!rows[i].missing[col]) {
                    if (a->attlen==-1) d=PointerGetDatum(PG_DETOAST_DATUM(d));
                    rows[i].data[col]=datumCopy(d,a->attbyval,a->attlen);
                } else rows[i].data[col]=0;
            }
        }
        q.clear();
    }
};
