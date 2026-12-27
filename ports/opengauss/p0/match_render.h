// Flatten the projected trails across a whole batch. Reuse the same
// deduplicating native entity fetcher as a scalar RETURN n, r.
void render(Reader &reader) {
    auto part=(MatchBatch*)palloc0(sizeof(MatchBatch));
    auto one=(MatchProgram*)palloc0(sizeof(MatchProgram));
    one->ncols=one->nslots=1;
    GraphPlan fields={};
    Native n={fields,desc,output};
    n.metadata();
    Datum *targets[MATCH_BATCH];
    auto flush=[&]() {
        if (!part->size) return;
        part->fetch(reader,*one,0,n,stats,true);
        for (int j=0;j<part->size;j++) *targets[j]=part->rows[j].data[0];
        part->size=0;
    };
    for (int edge=0;edge<=1;edge++) {
        one->slots[0].kind=edge ? GM_EDGE : GM_VERTEX;
        one->cols[0].field=edge ? REL_OBJECT : SOURCE_OBJECT;
        for (int c=0;c<p->ncols;c++) if (p->cols[c].trace && !p->cols[c].count) {
            bool path=p->slots[p->cols[c].slot].kind==GM_PATH;
            if (!path && !edge) continue;
            for (int i=0;i<batch->size;i++) if (batch->keep[i]) {
                Trail &trail=batch->trails[c][i];
                for (int k=path ? edge : 0;k<trail.count;k+=path ? 2 : 1) {
                    targets[part->size]=trail.objects+k;
                    part->add(*one,trail.refs+k);
                    if (part->size==MATCH_BATCH) flush();
                }
            }
        }
        flush();
    }
    for (int c=0;c<p->ncols;c++) if (p->cols[c].trace)
        for (int i=0;i<batch->size;i++) if (batch->keep[i]) {
            Trail &trail=batch->trails[c][i];
            batch->rows[i].data[c]=p->cols[c].count ? PointerGetDatum(trail.identity) :
                trail.render(p->slots[p->cols[c].slot].kind==GM_PATH);
            batch->rows[i].missing[c]=false;
        }
}
