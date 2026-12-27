#pragma once
// An entire batch shares the caller's statement snapshot. The index maps
// many occurrences to one physical tuple and then back to every binding.
enum { MATCH_BATCH=256 };
struct MatchBatch {
    const char *base;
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
        Relation rel=graphRelation(edge ? "edge" : "person");
        Projection project={};
        project.init(rel,edge,base);
        Filter filter={};
        if (test) filter.bind(rel,g);
        int attrs[MAX_OUTPUTS]={};
        for (int j=0;j<nc;j++) {
            int col=cols[j];
            Field f=p.cols[col].field;
            if (f==REL_OBJECT || f==SOURCE_OBJECT || f==TYPE_NAME || f==SOURCE_LABELS) continue;
            attrs[j]=propertyAtt(rel,g,f);
            auto a=TupleDescAttr(rel->rd_att,attrs[j]-1);
            auto b=col<p.visible ? TupleDescAttr(n.desc,col) : nullptr;
            if (!internal && b && !p.cols[col].count && (a->atttypid!=b->atttypid ||
                (b->atttypmod>=0 && b->atttypmod!=a->atttypmod)))
                elog(ERROR,"pgadj: RETURN type mismatch at column %d",col+1);
        }
        const MatchStep *binding=nullptr;
        int owner=0;
        IndexAccess path={};
        TupleTableSlot *buffer=nullptr;
        if (edge) {
            if (!internal) {
                for (int i=0;i<p.nsteps;i++) if (p.steps[i].edge==slot) binding=p.steps+i;
                if (!binding) elog(ERROR,"pgadj: unbound edge property");
            }
            buffer=MakeSingleTupleTableSlot(rel->rd_att,false,rel->rd_tam_ops);
        } else {
            owner=graphAtt(rel,"x1ref",INT8OID);
            if (!path.open(rel,project.key,2,0)) elog(ERROR,"pgadj: missing vertex key UBTree");
        }
        // A binding is never deduplicated, only its physical fetch. Keep
        // endpoint checks per occurrence, including reversed expansions.
        struct Hit { int first,type; int64 key,src,dst; };
        auto hits=(Hit*)palloc0(sizeof(Hit)*2*MATCH_BATCH);
        bool used=false;
        for (int i=0;i<size;i++) if (keep[i]) {
            int64 ref=refs[slot][i], key=edge ? int64(uint64(ref)&TID_MASK) : ref;
            unsigned k=RefSet::hash(key)%(2*MATCH_BATCH);
            while (hits[k].first && hits[k].key!=key) k=(k+1)%(2*MATCH_BATCH);
            Hit &hit=hits[k];
            if (hit.first) {
                ++stats.hits;
                int prior=hit.first-1;
                keep[i]=keep[prior];
                if (keep[i]) for (int j=0;j<nc;j++) {
                    int col=cols[j];
                    rows[i].missing[col]=rows[prior].missing[col];
                    rows[i].data[col]=rows[prior].data[col];
                }
            } else {
                hit.first=i+1;
                hit.key=key;
                used=true;
                UHeapTuple row;
                if (edge) {
                    auto tid=edgePosition(ref);
                    alignas(8) char bytes[BLCKSZ];
                    UHeapTupleData tuple={};
                    tuple.t_bucketId=InvalidBktId;
                    tuple.disk_tuple=(UHeapDiskTuple)bytes;
                    if (!UHeapFetchRow(rel,&tid,GetActiveSnapshot(),buffer,&tuple))
                        elog(ERROR,"pgadj: missing edge property row");
                    row=(UHeapTuple)buffer->tts_tuple;
                    hit.src=DatumGetInt64(required(rel,row,project.source));
                    hit.dst=DatumGetInt64(required(rel,row,project.target));
                    hit.type=DatumGetInt32(required(rel,row,project.type));
                    ++stats.edges;
                } else {
                    path.seek(Int64GetDatum(reader.word(ref,X1,2)));
                    row=path.next();
                    if (!row || DatumGetInt64(required(rel,row,owner))!=ref)
                        elog(ERROR,"pgadj: stale vertex reference");
                    ++stats.vertices;
                }
                keep[i]=filter.accepts(rel,row);
                if (keep[i]) for (int j=0;j<nc;j++) {
                    int col=cols[j];
                    rows[i].data[col]=project.field(reader,row,p.cols[col].field,attrs[j],&rows[i].missing[col]);
                }
            }
            if (binding) {
                int64 a=refs[binding->from][i], b=refs[binding->to][i];
                bool reverse=edgeDir[slot][i]<0;
                if (hit.src!=(reverse ? b : a) || hit.dst!=(reverse ? a : b) ||
                    hit.type!=edgeType[slot][i]) elog(ERROR,"pgadj: edge and adjacency disagree");
            }
        }
        if (used) ++stats.batches;
        path.close();
        if (buffer) ExecDropSingleTupleTableSlot(buffer);
        relation_close(rel,AccessShareLock);
    }
};
