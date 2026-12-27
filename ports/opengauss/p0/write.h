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

static void write_vertex(const GraphPlan &p,Scalar *fields,Result &out)
{
    Dml sql;
    Scalar key=fields[SOURCE_KEY], ts={p.value.literal,!p.value.set};
    if (p.action==NEW_NODE) {
        sql.perform("SELECT pg_advisory_xact_lock($1)",{key});
        sql.exec("INSERT INTO pgadj_p0.x1(flags,reserved_word,kid) VALUES(0,1,$1) "
                 "RETURNING pgadj_p0.ref(1,ctid)",{key});
        Scalar x=sql.field(1);
        sql.clear();
        sql.exec(p.physical_edges ? "INSERT INTO pgadj_p0.person(kid,x1ref,ts) VALUES($1,$2,$3)" :
                 "INSERT INTO pgadj_p0.person(kid,name,x1ref,ts) "
                 "SELECT $1,vertex_label,$2,$3 FROM pgadj_p0.graph_mapping",{key,x,ts});
        sql.changed();
        fields[SOURCE_TS]=ts;
    } else if (p.action==CHANGE_NODE) {
        sql.perform("SELECT pg_advisory_xact_lock_shared($1)",{key});
        sql.exec("UPDATE pgadj_p0.person SET ts=$2 WHERE kid=$1",{key,ts});
        if (!sql.count) { sql.clear(); return; }
        sql.changed();
        fields[SOURCE_TS]=ts;
    } else {
        sql.perform("SELECT pg_advisory_xact_lock($1)",{key});
        Entity old;
        if (!old.lookup(key.number,false)) return;
        fields[SOURCE_TS]=old.ts;
        sql.exec("SELECT pgadj_p0.delete_person($1,$2=1)",{key,val(p.detach)});
        if (!sql.field(1).number) elog(ERROR,"pgadj: vertex disappeared");
        sql.clear();
    }
    out.emit(fields);
}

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
    else if (!physical)
        sql.exec("INSERT INTO pgadj_p0.edge(eid,src,dst,rel_type,ts) VALUES($1,$2,$3,$4::integer,$5)",
                 {handle,s,t,type,ts});
    if (physical && deleting && sql.count==1) ts=sql.field(1);
    if (deleting || !physical) sql.changed();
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
    Dml sql;
    sql.perform("SELECT pg_advisory_xact_lock_shared(least($1,$2))",{src,dst});
    if (src.number!=dst.number)
        sql.perform("SELECT pg_advisory_xact_lock_shared(greatest($1,$2))",{src,dst});
    // Serialize the absent-edge check for MERGE, before resolving the
    // current snapshot. Negative first keys are disjoint from P2's positive
    // store references. Colliding pairs can wait but never share results.
    Scalar first=val(-1-int64(uint64(src.number)&0x3fffffff));
    Scalar second=val(int64(uint64(dst.number)&0x7fffffff));
    sql.perform(creating ?
        "SELECT pg_advisory_xact_lock_shared($1::integer,$2::integer)" :
        "SELECT pg_advisory_xact_lock($1::integer,$2::integer)",{first,second});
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

static void write_relationship(const GraphPlan &p,int type,Scalar *fields,Result &out)
{
    Dml sql;
    Scalar src=fields[p.reverse ? PEER_KEY : SOURCE_KEY];
    Scalar dst=fields[p.reverse ? SOURCE_KEY : PEER_KEY];
    Scalar typ=val(type), ts={p.value.literal,!p.value.set};
    lock_pair(src,dst,p.action==NEW_EDGE);
    // One fresh snapshot after both lifetime locks and the pair lock.
    sql.exec("SELECT a.x1ref,b.x1ref FROM pgadj_p0.person a,pgadj_p0.person b "
             "WHERE a.kid=$1 AND b.kid=$2",{src,dst});
    if (!sql.count) { sql.clear(); return; }
    Scalar s=sql.field(1), d=sql.field(2);
    sql.clear();
    if (p.action!=NEW_EDGE) {
        Dml matches;
        // SET validates the TID, both owners and type in UPDATE itself.
        // DELETE RETURNING supplies the pre-delete value. Do not fetch and
        // sort the same heap rows first. Plain MERGE still needs the old ts.
        const bool handlesOnly=p.physical_edges && (p.value.set || p.action==DROP_EDGE);
        const char *matchSql;
        if (handlesOnly)
            matchSql="SELECT n.eid FROM pgadj_p0.neighbors($1,$2::integer,1,$3) n";
        else if (p.physical_edges)
            matchSql="SELECT pgadj_p0.edge_ref(ctid),ts FROM pgadj_p0.edge "
                     "WHERE ctid=ANY(ARRAY(SELECT pgadj_p0.edge_tid(n.eid) "
                     "FROM pgadj_p0.neighbors($1,$2::integer,1,$3) n)) "
                     "AND src=$1 AND dst=$3 AND rel_type=$2";
        else
            matchSql="SELECT eid,ts FROM pgadj_p0.edge WHERE eid=ANY(ARRAY(SELECT n.eid "
                     "FROM pgadj_p0.neighbors($1,$2::integer,1,$3) n)) "
                     "AND src=$1 AND dst=$3 AND rel_type=$2 ORDER BY 1";
        matches.exec(matchSql,{s,typ,d});
        // Directed pairs can have multiple parallel edges. Lock the full
        // set in physical order once before the first adjacency edit. Pure
        // in-place property updates never request either structural lock.
        bool guarded=false;
        auto guardParallel=[&]() {
            if (guarded || !p.physical_edges || matches.count<2) return;
            lock_parallel(s,d,type,matches);
            guarded=true;
        };
        if (p.action==DROP_EDGE) guardParallel();
        for (uint32 i=0;i<matches.count;i++) {
            Scalar id=matches.field(1,i);
            fields[REL_ID]=id;
            if (!handlesOnly) fields[REL_TS]=matches.field(2,i);
            if (p.action==DROP_EDGE)
                fields[REL_TS]=change_adjacency(s,d,id,typ,fields[REL_TS],true,p.physical_edges);
            else if (p.value.set) {
                if (p.physical_edges) {
#ifdef PGADJ_PROFILE_EDGE_UPDATE
                    double start=edge_clock_us();
#endif
                    sql.exec("UPDATE pgadj_p0.edge SET ts=$1 WHERE ctid=pgadj_p0.edge_tid($2) "
                             "AND src=$3 AND dst=$4 AND rel_type=$5 RETURNING pgadj_p0.edge_ref(ctid,$2)",
                             {ts,id,s,d,typ});
#ifdef PGADJ_PROFILE_EDGE_UPDATE
                    double updated=edge_clock_us();
#endif
                    if (sql.count!=1) sql.changed();
                    Scalar next=sql.field(1);
                    sql.clear();
                    bool moved=next.number!=id.number;
#ifdef PGADJ_PROFILE_EDGE_UPDATE
                    double checked=edge_clock_us();
#endif
                    if (moved) {
                        guardParallel();
                        sql.perform("SELECT pgadj_p0.retarget($1,$2,$3::integer,$4,$5)",
                                    {s,d,typ,id,next});
                    }
#ifdef PGADJ_PROFILE_EDGE_UPDATE
                    double repair=moved ? edge_clock_us()-checked : 0;
                    elog(NOTICE,"pgadj EU update_returning_us=%.2f check_us=%.2f repair_us=%.2f moved=%d",
                         updated-start,checked-updated,repair,int(moved));
#endif
                } else {
                    sql.exec("UPDATE pgadj_p0.edge SET ts=$1 WHERE eid=$2 AND src=$3 AND dst=$4",
                             {ts,id,s,d});
                    sql.changed();
                }
                fields[REL_TS]=ts;
            }
            out.emit(fields);
        }
        matches.clear();
        if (matches.count || p.action!=MERGE_EDGE) return;
    }
    Scalar id=val(p.eid.literal);
    if (p.physical_edges) {
        // Both endpoint lifetimes and the pair are already protected. An
        // unpublished insert is private until both sides have been installed.
        sql.exec("INSERT INTO pgadj_p0.edge(src,dst,rel_type,ts) VALUES($1,$2,$3::integer,$4) "
                 "RETURNING pgadj_p0.edge_ref(ctid)",{s,d,typ,ts});
        if (sql.count!=1) elog(ERROR,"pgadj: missing inserted edge");
        id=sql.field(1);
        sql.clear();
    } else if (!p.eid.set) {
        do {
            sql.exec("SELECT nextval('pgadj_p0.cypher_eid')::bigint");
            id=sql.field(1);
            sql.clear();
            sql.exec("SELECT 1 FROM pgadj_p0.edge WHERE eid=$1",{id});
            sql.clear();
        } while (sql.count);
    }
    change_adjacency(s,d,id,typ,ts,false,p.physical_edges);
    fields[REL_TS]=ts;
    fields[REL_ID]=id;
    out.emit(fields);
}
static void execute_write(const GraphPlan &p,int type,Result &out)
{
    Dml sql;
    sql.perform("SELECT pgadj_p0.check_writer()");
    Scalar fields[DEGREE+1]={};
    fields[SOURCE_KEY]=val(p.key.literal);
    fields[PEER_KEY]=val(p.peer.literal);
    if (p.expand) write_relationship(p,type,fields,out);
    else write_vertex(p,fields,out);
}
