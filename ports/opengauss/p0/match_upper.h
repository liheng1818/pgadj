// One native upper query on the completed bindings. Equal-length column
// vectors are unnest'ed together in one projection, never one FROM per hop.
// Projection ordinals are compiler-generated. All inputs are typed Datums.
struct UpperColumn {
    Datum *values;
    bool *missing, byval;
    int16 len;
    char align;
    Oid type, array;
    void init(Oid t) {
        type=t;
        array=get_array_type(t);
        if (!array) elog(ERROR,"pgadj: unsupported blocking graph result type");
        get_typlenbyvalalign(t,&len,&byval,&align);
    }
    void append(int at,Datum value,bool null) {
        if (at==0 || (at>=256 && !(at&(at-1)))) {
            if (at>=(1<<25)) elog(ERROR,"pgadj: graph result vector too large");
            int n=at ? at*2 : 256;
            values=(Datum*)(at ? repalloc(values,n*sizeof(Datum)) : palloc(n*sizeof(Datum)));
            missing=(bool*)(at ? repalloc(missing,n) : palloc(n));
        }
        missing[at]=null;
        values[at]=null ? 0 : datumCopy(value,byval,len);
    }
    void project(Statement &q,int size,int i) {
        int lower=1;
        ArrayType *a=size ? construct_md_array(values,missing,1,&size,&lower,type,len,byval,align)
                          : construct_empty_array(type);
        q.add(i ? ",unnest(" : "unnest(");
        q.bind(array,PointerGetDatum(a));
        appendStringInfo(&q.buf,") AS c%d",i);
    }
};

struct Upper {
    UpperColumn cols[MAX_OUTPUTS*2];
    int hidden[MAX_OUTPUTS],n,size;
    void init(const MatchProgram &p,Oid *inputs) {
        n=p.ncols;
        for (int i=0;i<p.ncols;i++) {
            cols[i].init(inputs[i]);
            const MatchColumn &c=p.cols[i];
            // Parallel edges with equal endpoints and properties are still
            // distinct entities. Keep their identity out of the public row.
            if ((p.distinct || p.aggregate) && c.field==REL_OBJECT && !c.length && !c.count) {
                hidden[i]=n;
                cols[n++].init(c.trace ? 17 : INT8_TYPE);
            }
        }
    }
    void append(const MatchProgram &p,Row &r,const MatchBatch &b) {
        for (int i=0;i<p.ncols;i++) {
            const MatchColumn &c=p.cols[i];
            if (c.slot<0) cols[i].append(size,Int64GetDatum(1),false);
            else cols[i].append(size,r.data[i],r.missing[i]);
            if (hidden[i]) cols[hidden[i]].append(size,c.trace ?
                PointerGetDatum(b.trails[i][b.pos-1].identity) : Int64GetDatum(b.refs[c.slot][b.pos-1]),false);
        }
        ++size;
    }
    void execute(const MatchProgram &p,TupleDesc desc,Result &out) {
        Statement q;
        q.add(p.distinct ? "SELECT DISTINCT " : "SELECT ");
        for (int i=0;i<n;i++) {
            if (i) q.add(",");
            if (i<p.ncols && p.cols[i].count)
                appendStringInfo(&q.buf,"count(%sc%d)",p.cols[i].unique ? "DISTINCT " : "",i);
            else appendStringInfo(&q.buf,"c%d",i);
        }
        q.add(" FROM (SELECT ");
        for (int i=0;i<n;i++) cols[i].project(q,size,i);
        q.add(") AS graph_rows");
        if (p.aggregate) {
            bool group=false;
            for (int i=0;i<n;i++) if (i>=p.ncols || !p.cols[i].count) {
                appendStringInfo(&q.buf,"%sc%d",group ? "," : " GROUP BY ",i);
                group=true;
            }
        }
        GraphPlan plan={};
        plan.ncols=p.visible;
        plan.nsort=p.nsort;
        memcpy(plan.order,p.order,sizeof(p.order));
        plan.limit=p.limit;
        Native native={plan,desc,out};
        native.ordering(q);
        if (p.skip.set) { q.add(" OFFSET "); q.num(p.skip.literal); }
        native.capture(q,true);
    }
};
