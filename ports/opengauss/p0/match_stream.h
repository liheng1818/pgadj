// SPI has its own context and lifetime. Only execution state and copied
// datums survive a return to the parent executor. No portal or pin survives.
MemoryContext state, batchContext;
MatchBatch *batch;
bool exhausted, reduced;
int64 skipped;
Oid inputs[MAX_OUTPUTS];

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
        Oid type=INT8_TYPE;
        if (MatchBatch::property(c))
            type=c.field>=EXTRA ? data[c.slot].native->oids[c.field] :
                 c.field==REL_OBJECT || c.field==SOURCE_OBJECT ? 3802 : INT8_TYPE;
        if (c.trace) type=c.count ? 17 : 3802;
        inputs[j]=type;
        if (j>=p->visible) continue;
        auto attr=TupleDescAttr(desc,j);
        if (c.count) type=INT8_TYPE;
        if (attr->attisdropped || type!=attr->atttypid)
            elog(ERROR,"pgadj: invalid column type at position %d",j+1);
    }
    MemoryContextSwitchTo(spi);
    if (SPI_finish()<0) elog(ERROR,"pgadj: cannot close graph SPI");
}
#include "match_render.h"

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
        if (!demand.keep(values,stats)) continue;
        if (p->traces) {
            MemoryContextSwitchTo(batchContext);
            for (int i=0;i<p->ncols;i++) if (p->cols[i].trace)
                batch->trails[i][batch->size].save(*p,walk,p->cols[i].slot,values);
            MemoryContextSwitchTo(state);
        }
        batch->add(*p,values,&walk);
    }
    if (batch->size) {
        if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: cannot open batch SPI");
        MemoryContext spi=MemoryContextSwitchTo(batchContext);
        for (int k=0;k<demand.nfetch;k++) {
            int i=demand.order[k];
            batch->fetch(reader,*p,i,*data[i].native,stats);
        }
        if (p->traces) render(reader);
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
void reduce() {
    reduced=true;
    output.context=state;
    MemoryContext old=MemoryContextSwitchTo(state);
    if (p->ncols==1 && p->cols[0].count && !p->cols[0].unique &&
        (p->cols[0].slot<0 || !MatchBatch::property(p->cols[0]))) {
        // A bound entity cannot be null. Fold the scalar count while pulling
        // instead of copying one value per path to an aggregate buffer.
        int64 count=0;
        while (nextBinding()) ++count;
        output.size=p->skip.literal ? 0 : 1;
        output.rows=(Row*)palloc0(sizeof(Row));
        output.rows[0].data[0]=Int64GetDatum(count);
    } else {
        MemoryContext work=AllocSetContextCreate(state,"pgadj graph upper",0,8192,1048576,STANDARD_CONTEXT,0,false);
        MemoryContextSwitchTo(work);
        Upper upper={};
        upper.init(*p,inputs);
        while (Row *r=nextBinding()) upper.append(*p,*r,*batch);
        if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: cannot open upper SPI");
        upper.execute(*p,desc,output);
        if (SPI_finish()<0) elog(ERROR,"pgadj: cannot close upper SPI");
        MemoryContextSwitchTo(state);
        work->mcxt_methods->mcxt_delete(work);
    }
    MemoryContextSwitchTo(old);
}
Row *next() {
    if (p->limit.set && stats.emitted>=p->limit.literal) {
        stats.stopped=!exhausted;
        return nullptr;
    }
    if (p->distinct || p->nsort || p->aggregate) {
        if (!reduced) reduce();
        return stats.emitted<output.size ? output.rows+stats.emitted++ : nullptr;
    }
    while (skipped<p->skip.literal) { if (!nextBinding()) return nullptr; ++skipped; }
    Row *r=nextBinding();
    if (r) ++stats.emitted;
    return r;
}
