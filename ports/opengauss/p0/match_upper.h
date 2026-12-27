// Full bindings stay in the kernel's sort/tuple stores. Only the current
// group and one output row need to survive a batch reset in the executor.
struct Upper {
    enum { WIDTH=2*MAX_OUTPUTS };
    const MatchProgram *plan;
    int width,ngroups,group[WIDTH],hidden[MAX_OUTPUTS];
    int budget;
    TupleDesc input,output;
    Tuplesortstate *groups,*ordered,*unique[MAX_OUTPUTS];
    Tuplestorestate *plain;
    TupleTableSlot *in,*previous,*out;
    TypeCacheEntry *compare[WIDTH];
    int64 counts[MAX_OUTPUTS];
    bool active;
    Row result;

    static Oid sortOp(Oid type,bool desc) {
        Oid lt,gt;
        get_sort_group_operators(type,!desc,false,desc,&lt,nullptr,&gt,nullptr);
        return desc ? gt : lt;
    }
    Tuplesortstate *sort(TupleDesc desc,int n,const int *order) {
        AttrNumber keys[WIDTH];
        Oid ops[WIDTH],collations[WIDTH];
        bool nulls[WIDTH];
        for (int i=0;i<n;i++) {
            keys[i]=abs(order[i]);
            auto a=TupleDescAttr(desc,keys[i]-1);
            nulls[i]=order[i]<0;
            ops[i]=sortOp(a->atttypid,nulls[i]);
            collations[i]=a->attcollation;
        }
        return tuplesort_begin_heap(desc,n,keys,ops,collations,nulls,budget,false);
    }
    void init(const MatchProgram &p,Oid *types) {
        plan=&p;
        budget=Max(128,u_sess->attr.attr_memory.work_mem);
        width=p.ncols;
        for (int i=0;i<p.ncols;i++) {
            const auto &c=p.cols[i];
            if ((p.distinct || p.aggregate) && !c.count && !c.length && c.field==REL_OBJECT)
                hidden[i]=width++;
        }
        input=CreateTemplateTupleDesc(width,false);
        output=CreateTemplateTupleDesc(p.ncols,false);
        for (int i=0;i<p.ncols;i++) {
            const auto &c=p.cols[i];
            TupleDescInitEntry(input,i+1,nullptr,types[i],-1,0);
            TupleDescInitEntry(output,i+1,nullptr,c.count ? INT8OID : types[i],-1,0);
            if (hidden[i]) TupleDescInitEntry(input,hidden[i]+1,nullptr,c.trace ? BYTEAOID : INT8OID,-1,0);
        }
        if (p.distinct || p.aggregate) {
            for (int i=0;i<width;i++) if (i>=p.ncols || !p.cols[i].count) {
                group[ngroups++]=i+1;
                compare[i]=lookup_type_cache(TupleDescAttr(input,i)->atttypid,TYPECACHE_CMP_PROC_FINFO);
                if (!compare[i]->cmp_proc) elog(ERROR,"pgadj: unsupported grouping type");
            }
        }
        in=MakeSingleTupleTableSlot(input);
        previous=MakeSingleTupleTableSlot(input);
        out=MakeSingleTupleTableSlot(output);
        if (ngroups) groups=sort(input,ngroups,group);
        if (p.nsort) {
            ordered=sort(output,p.nsort,p.order);
            if (p.limit.set && p.skip.literal<INT_MAX && p.limit.literal<INT_MAX-p.skip.literal)
                tuplesort_set_bound(ordered,p.limit.literal+p.skip.literal);
        } else plain=tuplestore_begin_heap(false,false,budget);
    }
    void emit(Datum *data,bool *missing) {
        ExecClearTuple(out);
        memcpy(out->tts_values,data,plan->ncols*sizeof(Datum));
        memcpy(out->tts_isnull,missing,plan->ncols*sizeof(bool));
        ExecStoreVirtualTuple(out);
        if (ordered) tuplesort_puttupleslot(ordered,out);
        else tuplestore_puttupleslot(plain,out);
    }
    bool sameGroup() {
        for (int j=0;j<ngroups;j++) {
            int i=group[j]-1;
            if (in->tts_isnull[i]!=previous->tts_isnull[i]) return false;
            if (in->tts_isnull[i]) continue;
            Oid coll=TupleDescAttr(input,i)->attcollation;
            if (DatumGetInt32(FunctionCall2Coll(&compare[i]->cmp_proc_finfo,coll,
                in->tts_values[i],previous->tts_values[i]))) return false;
        }
        return true;
    }
    void accumulate() {
        for (int i=0;i<plan->ncols;i++) {
            auto &c=plan->cols[i];
            if (!c.count || in->tts_isnull[i]) continue;
            if (!c.unique) { ++counts[i]; continue; }
            if (!unique[i]) {
                auto a=TupleDescAttr(input,i);
                unique[i]=tuplesort_begin_datum(a->atttypid,sortOp(a->atttypid,false),
                                                a->attcollation,false,budget,false);
            }
            tuplesort_putdatum(unique[i],in->tts_values[i],false);
        }
    }
    int64 distinctCount(int i) {
        auto a=TupleDescAttr(input,i);
        auto cache=lookup_type_cache(a->atttypid,TYPECACHE_CMP_PROC_FINFO);
        int64 n=0;
        Datum prior=0,d;
        bool missing;
        tuplesort_performsort(unique[i]);
        while (tuplesort_getdatum(unique[i],true,&d,&missing)) {
            if (!n || DatumGetInt32(FunctionCall2Coll(&cache->cmp_proc_finfo,a->attcollation,prior,d))) ++n;
            if (prior && !a->attbyval) pfree(DatumGetPointer(prior));
            prior=d;
        }
        if (prior && !a->attbyval) pfree(DatumGetPointer(prior));
        tuplesort_end(unique[i]);
        unique[i]=nullptr;
        return n;
    }
    void finishGroup() {
        Row row={};
        for (int i=0;i<plan->ncols;i++) {
            if (plan->cols[i].count) {
                row.data[i]=Int64GetDatum(unique[i] ? distinctCount(i) : counts[i]);
                counts[i]=0;
            } else {
                row.data[i]=previous->tts_values[i];
                row.missing[i]=previous->tts_isnull[i];
            }
        }
        emit(row.data,row.missing);
    }
    void append(const MatchProgram &p,Row &r,const MatchBatch &b) {
        if (!groups && !p.aggregate) { emit(r.data,r.missing); return; }
        ExecClearTuple(in);
        for (int i=0;i<p.ncols;i++) {
            auto &c=p.cols[i];
            in->tts_values[i]=c.slot<0 ? Int64GetDatum(1) : r.data[i];
            in->tts_isnull[i]=c.slot>=0 && r.missing[i];
            if (hidden[i]) {
                in->tts_values[hidden[i]]=c.trace ? PointerGetDatum(b.trails[i][b.pos-1].identity)
                                                   : Int64GetDatum(b.refs[c.slot][b.pos-1]);
                in->tts_isnull[hidden[i]]=false;
            }
        }
        ExecStoreVirtualTuple(in);
        if (groups) tuplesort_puttupleslot(groups,in);
        else accumulate();
    }
    static void track(Tuplesortstate *sorter,MatchMetrics &stats) {
        int method,space;
        long kb;
        tuplesort_get_stats(sorter,&method,&space,&kb);
        if (space==SORT_IN_DISK) stats.spillKB+=kb;
    }
    void finish(MatchMetrics &stats) {
        if (groups) {
            tuplesort_performsort(groups);
            track(groups,stats);
            while (tuplesort_gettupleslot(groups,true,in,nullptr)) {
                CHECK_FOR_INTERRUPTS();
                tableam_tslot_getallattrs(in);
                if (!active || !sameGroup()) {
                    if (active) finishGroup();
                    ExecCopySlot(previous,in);
                    tableam_tslot_getallattrs(previous);
                    active=true;
                }
                accumulate();
            }
            if (active) finishGroup();
            ExecClearTuple(in);
            tuplesort_end(groups);
            groups=nullptr;
        } else if (plan->aggregate) finishGroup();
        ExecClearTuple(out);
        if (ordered) { tuplesort_performsort(ordered); track(ordered,stats); }
    }
    Row *next() {
        bool found=ordered ? tuplesort_gettupleslot(ordered,true,out,nullptr)
                           : tuplestore_gettupleslot(plain,true,false,out);
        if (!found) return nullptr;
        tableam_tslot_getallattrs(out);
        memcpy(result.data,out->tts_values,plan->visible*sizeof(Datum));
        memcpy(result.missing,out->tts_isnull,plan->visible*sizeof(bool));
        return &result;
    }
    void close() {
        ExecDropSingleTupleTableSlot(in);
        ExecDropSingleTupleTableSlot(previous);
        ExecDropSingleTupleTableSlot(out);
        if (plain) tuplestore_end(plain);
        if (ordered) tuplesort_end(ordered);
    }
};
