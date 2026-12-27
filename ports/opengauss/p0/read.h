// Native operators for the bound one-hop plan. All SPI text is constant;
// variable names, aliases and parameter values never enter SQL text.
struct Scalar {
    int64 number;
    bool missing;
};
struct Query {
    uint32 count;
    SPITupleTable *table;
    void run(const char *sql,bool read,int n=0,Oid *types=nullptr,Datum *args=nullptr,
             const char *nulls=nullptr)
    {
        MemoryContext caller=CurrentMemoryContext;
        int rc=SPI_execute_with_args(sql,n,types,args,nulls,read,0,nullptr,raw_parser);
        // SPI may restore its procedure context, not the caller's batch context.
        MemoryContextSwitchTo(caller);
        if (rc<0) elog(ERROR,"pgadj: SPI execution failed (%d)",rc);
        count=SPI_processed;
        table=SPI_tuptable;
    }
    Scalar field(int col,uint32 i=0) const
    {
        if (!table || i>=count || col<1 || col>table->tupdesc->natts)
            elog(ERROR,"pgadj: unexpected query result");
        bool missing=false;
        Datum d=SPI_getbinval(table->vals[i],table->tupdesc,col,&missing);
        return {missing ? 0 : DatumGetInt64(d),missing};
    }
    char *string(int col,uint32 i=0) const
    {
        if (!table || i>=count) elog(ERROR,"pgadj: missing result");
        char *s=SPI_getvalue(table->vals[i],table->tupdesc,col);
        if (!s) elog(ERROR,"pgadj: null value");
        return s;
    }
    void clear() { if (table) SPI_freetuptable(table); table=nullptr; }
};

struct Entity {
    int64 ref;
    Scalar ts;
    bool lookup(int64 key,bool read)
    {
        Oid type=INT8_TYPE;
        Datum arg=Int64GetDatum(key);
        Query q;
        q.run("SELECT x1ref,ts FROM pgadj_p0.person WHERE kid=$1",read,1,&type,&arg);
        if (!q.count) { q.clear(); return false; }
        ref=q.field(1).number;
        ts=q.field(2);
        q.clear();
        return true;
    }
};
struct Row {
    Datum data[MAX_OUTPUTS];
    bool missing[MAX_OUTPUTS];
};
struct Result {
    Row *rows;
    int size, capacity;
    int64 limit;
    MemoryContext context;
    GraphPlan *plan;

    // Cypher nulls last for ASC, first for DESC.
    bool before(const Row &a,const Row &b) const
    {
        for (int i=0;i<plan->nsort;i++) {
            int key=plan->order[i], at=abs(key)-1;
            if (a.missing[at]!=b.missing[at]) return a.missing[at]==(key<0);
            int64 x=DatumGetInt64(a.data[at]), y=DatumGetInt64(b.data[at]);
            if (!a.missing[at] && x!=y) return (x<y)==(key>0);
        }
        return false;
    }
    void sink(int n)
    {
        int parent=0;
        while (2*parent+1<n) {
            int child=2*parent+1;
            if (child+1<n && before(rows[child],rows[child+1])) ++child;
            if (!before(rows[parent],rows[child])) break;
            Row tmp=rows[parent]; rows[parent]=rows[child]; rows[child]=tmp;
            parent=child;
        }
    }
    void finish()
    {
        if (plan->nsort)
            for (int n=size-1;n>0;n--) {
                Row tmp=rows[0]; rows[0]=rows[n]; rows[n]=tmp;
                sink(n);
            }
    }
    void emit(const Scalar *fields)
    {
        if (!plan->ncols || limit==0) return;
        Row item={};
        for (int i=0;i<plan->ncols;i++) {
            Scalar f=fields[plan->out[i]];
            item.missing[i]=f.missing;
            item.data[i]=Int64GetDatum(f.number);
        }
        if (size==limit) {
            if (plan->nsort && before(item,rows[0])) { rows[0]=item; sink(size); }
            return;
        }
        if (size==capacity) {
            if (capacity>=(1<<23)) elog(ERROR,"pgadj: result too large, use LIMIT");
            capacity=capacity ? 2*capacity : 16;
            rows=static_cast<Row*>(rows ? repalloc(rows,capacity*sizeof(Row))
                                         : MemoryContextAlloc(context,capacity*sizeof(Row)));
        }
        int i=size++;
        if (plan->nsort)
            while (i && before(rows[(i-1)/2],item)) {
                rows[i]=rows[(i-1)/2]; i=(i-1)/2;
            }
        rows[i]=item;
    }
};

// Read relationship properties in batches, preserving adjacency order.
struct PropertyBatch {
    static const int N=256;
    int count;
    Datum ids[N];
    int64 keys[N];
    Scalar values[N];
    void load(bool physical)
    {
        // Keep the original keys for restoring traversal order. A native
        // tid[] predicate lets Ustore fetch with the caller's MVCC snapshot.
        ItemPointerData tids[N];
        Datum args[N];
        if (physical) {
            for (int i=0;i<count;i++) {
                tids[i]=edgePosition(DatumGetInt64(ids[i]));
                args[i]=PointerGetDatum(&tids[i]);
            }
        }
        ArrayType *a=physical ? construct_array(args,count,27,sizeof(ItemPointerData),false,'s')
                              : construct_array(ids,count,INT8_TYPE,sizeof(int64),true,'d');
        Oid type=physical ? 1010 : 1016; // tid[] or int8[]
        Datum arg=PointerGetDatum(a);
        Query q;
        q.run(physical ?
              "SELECT pgadj_p0.edge_ref(ctid),ts FROM pgadj_p0.edge WHERE ctid=ANY($1)" :
              "SELECT eid,ts FROM pgadj_p0.edge WHERE eid=ANY($1)",true,1,&type,&arg);
        if (q.count!=uint32(count)) elog(ERROR,"pgadj: missing edge property row");
        // The property row only knows its TID. Match on the physical address
        // under this snapshot, retaining full handles in the adjacency batch.
        auto key=[&](int64 id) { return physical ? int64(uint64(id) & TID_MASK) : id; };
        int index[2*N]={};
        for (int i=0;i<count;i++) {
            unsigned pos=unsigned(q.field(1,i).number)%(2*N);
            while (index[pos]) pos=(pos+1)%(2*N);
            index[pos]=i+1;
        }
        for (int i=0;i<count;i++) {
            int64 id=key(DatumGetInt64(ids[i]));
            unsigned pos=unsigned(id)%(2*N);
            while (index[pos] && key(q.field(1,index[pos]-1).number)!=id) pos=(pos+1)%(2*N);
            if (!index[pos]) elog(ERROR,"pgadj: adjacency and edge disagree");
            values[i]=q.field(2,index[pos]-1);
        }
        q.clear();
        pfree(a);
    }
};

static int64 degree(Reader &r,int64 owner,int type,bool reverse)
{
    int64 x[16];
    r.load(owner,X1,x);
    DenseCursor cursor(r,owner,DenseCursor::COUNTS,type);
    if (x[5]) cursor.visit(x[5]);
    if (!cursor.foundType) {
        Frame f;
        r.sparse(owner,x,f);
        cursor.sparse(f);
    }
    return cursor.counts[reverse ? 1 : 0]+cursor.counts[2];
}

static bool passes(const GraphPlan &p,const Scalar *fields)
{
    if (!p.filter.set) return true;
    Scalar x=fields[p.tested];
    if (x.missing) return false;
    int64 v=p.filter.literal;
    return p.compare & (x.number<v ? 1 : x.number==v ? 2 : 4);
}

static void execute_read(const GraphPlan &p,int type,Result &out)
{
    Entity src={},peer={};
    Scalar fields[DEGREE+1]={};
    bool count=p.out[0]==DEGREE;
    if (!out.limit) return;
    if (!src.lookup(p.key.literal,true) || (p.peer.set && !peer.lookup(p.peer.literal,true))) {
        if (count) out.emit(fields);
        return;
    }
    fields[SOURCE_KEY].number=p.key.literal;
    fields[SOURCE_TS]=src.ts;
    if (!p.expand) { if (passes(p,fields)) out.emit(fields); return; }
    Reader r;
    if (count && !p.peer.set && !p.filter.set) {
        fields[DEGREE].number=degree(r,src.ref,type,p.reverse);
        out.emit(fields);
    } else {
        bool props=p.filter.set && p.tested==REL_TS, keys=false;
        for (int i=0;i<p.ncols;i++) {
            props |= p.out[i]==REL_TS;
            keys |= p.out[i]==PEER_KEY;
        }
        auto cur=static_cast<NeighborCursor*>(palloc0(sizeof(NeighborCursor)));
        cur->start(r,src.ref,type,p.reverse ? -1 : 1,peer.ref,p.nsort || count || p.filter.set ? -1 : out.limit);
        PropertyBatch b={};
        int64 a[4];
        do {
            b.count=0;
            while (b.count<b.N && cur->next(r,a)) {
                b.ids[b.count]=Int64GetDatum(a[1]);
                if (keys) b.keys[b.count]=p.peer.set ? p.peer.literal : r.word(a[0],X1,2);
                ++b.count;
            }
            if (count && !p.filter.set) fields[DEGREE].number+=b.count;
            else {
                if (props && b.count) b.load(p.physical_edges);
                for (int i=0;i<b.count;i++) {
                    fields[REL_ID].number=DatumGetInt64(b.ids[i]);
                    fields[REL_TS]=b.values[i];
                    fields[PEER_KEY].number=b.keys[i];
                    if (passes(p,fields)) {
                        if (count) ++fields[DEGREE].number;
                        else out.emit(fields);
                    }
                }
            }
        } while (b.count==b.N);
        if (count) out.emit(fields);
    }
    r.close();
}
