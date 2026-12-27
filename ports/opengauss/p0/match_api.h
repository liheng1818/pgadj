#pragma once
#include "match.h"

struct MatchMetrics {
    int64 spillKB,edgeSeeks,seeks,scans,starts, arcs, expansions, matches, rejected, visits, duplicate, batches,
          vertices, edges, hits, stopped, emitted, maxDepth;
    struct Step { int64 opens, examined, repeated, yields; } steps[GM_STEPS];
    void add(const MatchMetrics &m) {
        spillKB+=m.spillKB; edgeSeeks+=m.edgeSeeks;
        seeks+=m.seeks; scans+=m.scans; starts+=m.starts; arcs+=m.arcs; expansions+=m.expansions;
        matches+=m.matches; rejected+=m.rejected; visits+=m.visits;
        duplicate+=m.duplicate; batches+=m.batches; vertices+=m.vertices;
        edges+=m.edges; hits+=m.hits; stopped+=m.stopped; emitted+=m.emitted;
        if (maxDepth<m.maxDepth) maxDepth=m.maxDepth;
        for (int i=0;i<GM_STEPS;i++) {
            steps[i].opens+=m.steps[i].opens;
            steps[i].examined+=m.steps[i].examined;
            steps[i].repeated+=m.steps[i].repeated;
            steps[i].yields+=m.steps[i].yields;
        }
    }
};

void *startGraphMatch(const MatchProgram*,TupleDesc,Datum,Datum);
void closeGraphMatch(void*);
bool pullGraphMatch(void*,Datum*,bool*,MatchMetrics*);
