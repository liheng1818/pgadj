// Cypher updates execute in the caller's transaction. Keep P2 lock ordering,
// snapshot rechecks and tree surgery shared with the storage regression API.
struct Dml : Query {
    void exec(const char *sql,std::initializer_list<Scalar> input={})
    {
        Oid types[8];
        Datum values[8];
        char nulls[9]={};
        int n=0;
        for (auto v:input) {
            if (n==8) elog(ERROR,"pgadj: too many DML parameters");
            types[n]=INT8_TYPE;
            values[n]=Int64GetDatum(v.number);
            nulls[n]=v.missing ? 'n' : ' ';
            ++n;
        }
        run(sql,false,n,types,values,nulls);
    }
    void perform(const char *sql,std::initializer_list<Scalar> input={})
    {
        exec(sql,input);
        clear();
    }
    void changed()
    {
        if (count!=1)
            ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                           errmsg("pgadj: concurrent modification, retry transaction")));
        clear();
    }
};
static Scalar val(int64 n) { return {n,false}; }

// The source and destination in a left-arrow query are reversed only for
// storage. Projection variables still mean the original query endpoints.
static Scalar change_adjacency(Scalar src,Scalar dst,Scalar handle,Scalar type,Scalar ts,
                               bool deleting,bool physical)
{
    Dml sql;
    // src and dst are the X1 references resolved after the pair lock.
    sql.exec("SELECT pgadj_p0.lock_routes($1,$2,$3,$4::integer,$5=1)",
             {src,dst,handle,type,val(deleting)});
    int64 endpoints[5];
    bool missing=false;
    Datum d=SPI_getbinval(sql.table->vals[0],sql.table->tupdesc,1,&missing);
    if (missing)
        ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                       errmsg("pgadj: relationship changed, retry transaction")));
    ArrayType *a=DatumGetArrayTypeP(d);
    if (ARR_NDIM(a)!=1 || ARR_DIMS(a)[0]!=5 || readArray(a,endpoints)!=5 ||
        endpoints[2]!=type.number) elog(ERROR,"pgadj: invalid locked endpoints");
    sql.clear();
    Scalar s=val(endpoints[0]),t=val(endpoints[1]);
    if (deleting)
        sql.exec(physical ?
                 "DELETE FROM pgadj_p0.edge WHERE ctid=pgadj_p0.edge_tid($1) AND src=$2 AND dst=$3 AND rel_type=$4 RETURNING ts" :
                 "DELETE FROM pgadj_p0.edge WHERE eid=$1 AND src=$2 AND dst=$3 AND rel_type=$4",
                 {handle,s,t,type});
    if (physical && deleting && sql.count==1) ts=sql.field(1);
    if (deleting) sql.changed();
    auto side=[&](bool inbound) {
        sql.perform("SELECT pgadj_p0.edit_side($1,$2,$3,$4::integer,$5=1,$6=0)",
                    {inbound?t:s,inbound?s:t,val(inbound ? -handle.number : handle.number),
                     type,val(deleting),val(endpoints[inbound?4:3])});
    };
    if (t.number<s.number) side(true);
    side(false);
    if (t.number>s.number) side(true);
    return ts;
}

#ifdef PGADJ_PROFILE_EDGE_UPDATE
// Opt-in development build only. Never log keys or property values.
static double edge_clock_us()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return double(t.tv_sec)*1e6 + double(t.tv_nsec)*1e-3;
}
#endif

static void lock_pair(Scalar src,Scalar dst,bool creating)
{
    lockKey(Min(src.number,dst.number),true);
    if (src.number!=dst.number) lockKey(Max(src.number,dst.number),true);
    // Serialize the absent-edge check for MERGE, before resolving the
    // current snapshot. Negative first keys are disjoint from P2's positive
    // store references. Colliding pairs can wait but never share results.
    lockParts(-1-int32(uint64(src.number)&0x3fffffff),int32(uint64(dst.number)&0x7fffffff),creating);
}

static void lock_parallel(Scalar s,Scalar d,int type,const Query &matches)
{
    Dml sql;
    auto keys=static_cast<Datum*>(palloc(sizeof(Datum)*matches.count));
    for (uint32 j=0;j<matches.count;++j) keys[j]=Int64GetDatum(matches.field(1,j).number);
    auto refs=construct_array(keys,matches.count,INT8_TYPE,sizeof(int64),true,'d');
    Oid types[]={INT8_TYPE,INT8_TYPE,INT8_TYPE,1016};
    Datum args[]={Int64GetDatum(s.number),Int64GetDatum(d.number),Int64GetDatum(type),PointerGetDatum(refs)};
    sql.run("SELECT pgadj_p0.lock_existing($1,$2,$3::integer,$4)",false,4,types,args);
    sql.clear();
    pfree(refs);
    pfree(keys);
}
