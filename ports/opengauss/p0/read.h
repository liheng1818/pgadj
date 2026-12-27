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
    void clear() { if (table) SPI_freetuptable(table); table=nullptr; }
};

struct Entity {
    int64 ref;
    Scalar ts;
    bool lookup(int64 key)
    {
        {
            Relation rel=graphRelation("person");
            IndexAccess path={};
            if (!path.open(rel,graphAtt(rel,"kid",INT8OID),2,Int64GetDatum(key)))
                elog(ERROR,"pgadj: missing vertex UBTree");
            path.seek(Int64GetDatum(key));
            auto row=path.next();
            bool found=row!=nullptr;
            if (found) {
                ref=DatumGetInt64(required(rel,row,graphAtt(rel,"x1ref",INT8OID)));
                Datum value=uheap_getattr(row,graphAtt(rel,"ts",INT8OID),rel->rd_att,&ts.missing);
                ts.number=ts.missing ? 0 : DatumGetInt64(value);
            }
            path.close();
            relation_close(rel,AccessShareLock);
            return found;
        }

    }
};
struct Row {
    Datum data[MAX_OUTPUTS];
    bool missing[MAX_OUTPUTS];
};
struct Result {
    Row *rows;
    int size;
    MemoryContext context;
};
