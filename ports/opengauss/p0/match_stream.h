// SPI has its own context and lifetime. Only execution state and copied
// datums survive a return to the parent executor. No portal or pin survives.
MemoryContext state, batchContext;
MatchBatch *batch;
bool exhausted;

void start(MatchProgram *plan,TupleDesc result,Datum graph,Datum params) {
    p=plan;
    desc=result;
    state=CurrentMemoryContext;
    batchContext=AllocSetContextCreate(state,"pgadj graph batch",0,8192,1048576,STANDARD_CONTEXT,0,false);
    batch=(MatchBatch*)palloc0(sizeof(*batch));
    if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: cannot open graph SPI");
    MemoryContext spi=MemoryContextSwitchTo(state);
    setup(graph,params);
    demand.bind(*p);
    for (int j=0;j<p->ncols;j++) {
        MatchColumn &c=p->cols[j];
        auto attr=TupleDescAttr(desc,j);
        Oid type=INT8_TYPE;
        if (!c.count && MatchBatch::property(c))
            type=c.field>=EXTRA ? data[c.slot].native->oids[c.field] :
                 c.field==REL_OBJECT || c.field==SOURCE_OBJECT ? 3802 : INT8_TYPE;
        if (attr->attisdropped || type!=attr->atttypid)
            elog(ERROR,"pgadj: invalid column type at position %d",j+1);
    }
    MemoryContextSwitchTo(spi);
    if (SPI_finish()<0) elog(ERROR,"pgadj: cannot close graph SPI");
}
bool refill() {
    if (exhausted) return false;
    MemoryContextReset(batchContext);
    batch->pos=batch->size=0;
    MemoryContext old=MemoryContextSwitchTo(state);
    Reader reader;
    int cap=MATCH_BATCH;
    if (!p->aggregate && !p->nsort && !p->distinct && p->limit.set)
        cap=int(Min(int64(cap),p->limit.literal-stats.emitted));
    while (batch->size<cap) {
        if (!candidate(reader)) { exhausted=true; break; }
        ++stats.matches;
        if (demand.keep(values,stats)) batch->add(*p,values);
    }
    if (batch->size) {
        if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: cannot open batch SPI");
        MemoryContext spi=MemoryContextSwitchTo(batchContext);
        for (int k=0;k<demand.nfetch;k++) {
            int i=demand.order[k];
            batch->fetch(reader,*p,i,*data[i].native,stats);
        }
        MemoryContextSwitchTo(spi);
        if (SPI_finish()<0) elog(ERROR,"pgadj: cannot close batch SPI");
    }
    reader.close();
    MemoryContextSwitchTo(old);
    return batch->size!=0;
}
Row *nextBinding() {
    for (;;) {
        if (batch->pos==batch->size && !refill()) return nullptr;
        int i=batch->pos++;
        if (batch->keep[i]) return batch->rows+i;
    }
}
Row *next() {
    if (p->limit.set && stats.emitted>=p->limit.literal) {
        stats.stopped=!exhausted;
        return nullptr;
    }
    Row *r=nextBinding();
    if (r) ++stats.emitted;
    return r;
}
