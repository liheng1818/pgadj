#pragma once

// Executor-owned tuples and indexes. Neither half of a vertex is published
// separately. A duplicate business key or failed property constraint aborts
// the entire statement, including its X1 insertion.
static Relation graphInsertRelation(const char *name)
{
    Relation r=graphRelation(name,RowExclusiveLock);
    if (pg_class_aclcheck(RelationGetRelid(r),GetUserId(),ACL_INSERT)!=ACLCHECK_OK)
        ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                       errmsg("pgadj: cannot insert into %s",name)));
    return r;
}

static int64 insertX1(int64 key,int floor)
{
    if (floor<1 || floor>64 || (floor&(floor-1))) elog(ERROR,"pgadj: invalid shard floor");
    graphDml::WriteTarget target={};
    target.open(graphInsertRelation("x1"));
    auto desc=target.rel->rd_att;
    auto row=target.slot();
    if (desc->natts!=16 || graphAtt(target.rel,"reserved_word")!=2 || graphAtt(target.rel,"kid")!=3)
        elog(ERROR,"pgadj: unexpected X1 layout");
    for (int i=0;i<16;i++) {
        auto a=TupleDescAttr(desc,i);
        if (a->attisdropped || a->atttypid!=INT8OID || !a->attnotnull)
            elog(ERROR,"pgadj: invalid X1 column");
        row->tts_values[i]=Int64GetDatum(i==1 ? floor : i==2 ? key : 0);
        row->tts_isnull[i]=false;
    }
    ExecStoreVirtualTuple(row);
    ExecSimpleRelationInsert(target.estate,row,&target.part);
    auto tid=target.finish(row);
    int64 ref=(int64(X1)<<STORE_SHIFT) | (int64(ItemPointerGetBlockNumber(tid))<<BLOCK_SHIFT)
              | ItemPointerGetOffsetNumber(tid);
    pfree(tid);
    return ref;
}

struct InsertRow {
    graphDml::WriteTarget target;
    TupleTableSlot *row;
    bool *bound;
    void open(const char *name) {
        target.open(graphInsertRelation(name));
        row=target.slot();
        int n=target.rel->rd_att->natts;
        bound=(bool*)palloc0(n*sizeof(bool));
        memset(row->tts_isnull,true,n*sizeof(bool));
    }
    void put(int att,Datum d,bool missing=false) {
        if (bound[att-1]) elog(ERROR,"pgadj: duplicate assignment");
        bound[att-1]=true;
        row->tts_values[att-1]=d;
        row->tts_isnull[att-1]=missing;
    }
    void set(const char *name,Oid type,Datum value) {
        put(graphAtt(target.rel,name,type),value);
    }
    void property(const GraphPlan &p,const Binding &b) {
        int att=propertyAtt(target.rel,p,b.field);
        auto a=TupleDescAttr(target.rel->rd_att,att-1);
        auto &v=b.input;
        put(att,v.null_value ? 0 : typedInput(a->atttypid,v,a->atttypmod),v.null_value);
    }
    void insert() {
        auto desc=target.rel->rd_att;
        for (int i=0;i<desc->natts;i++) {
            auto a=TupleDescAttr(desc,i);
            if (a->attisdropped || bound[i] || !a->atthasdef) continue;
            Node *def=build_column_default(target.rel,i+1,true);
            if (!def) continue;
            auto expr=ExecPrepareExpr((Expr*)def,target.estate);
            auto ctx=GetPerTupleExprContext(target.estate);
            row->tts_values[i]=ExecEvalExprSwitchContext(expr,ctx,&row->tts_isnull[i]);
        }
        ExecStoreVirtualTuple(row);
        ExecSimpleRelationInsert(target.estate,row,&target.part);
    }
};

// The graph key is an application value. Reserve generated candidates in
// statement order, without advancing the caller's command counter.
struct VertexInsert {
    uint64 next;
    bool seeded;

    int64 reserve(const Input &key) {
        if (key.set) { lockKey(key.literal,false); return key.literal; }
        const uint64 stride=UINT64_C(0x9e3779b97f4a7c15);
        if (!seeded) {
            // Adjacent XIDs must not walk the tail of the same range after
            // a multi-row CREATE. Mix transaction, statement and row using
            // independent steps. Uniqueness still belongs to the UBTree.
            next=uint64(GetTopTransactionId())*UINT64_C(0xbf58476d1ce4e5b9)
                +uint64(GetCurrentCommandId(false))*UINT64_C(0x94d049bb133111eb);
            seeded=true;
        }
        for (int i=0;i<64;i++) {
            int64 candidate=-1-int64(next & INT64_MAX);
            next+=stride;
            if (!DatumGetBool(DirectFunctionCall1(pg_try_advisory_xact_lock_int8,
                                                  Int64GetDatum(candidate)))) continue;
            Entity entity;
            if (!entity.lookup(candidate,true)) return candidate;
        }
        elog(ERROR,"pgadj: cannot allocate a free vertex key");
        return 0;
    }

    void create(const GraphPlan &p,int64 key,const char *name,int floor,
                TupleDesc desc=nullptr,Result *result=nullptr,const char *base=nullptr) {
        int64 ref=insertX1(key,floor);
        InsertRow person={};
        person.open("person");
        person.set("kid",INT8OID,Int64GetDatum(key));
        person.set("x1ref",INT8OID,Int64GetDatum(ref));
        if (name) person.set("name",TEXTOID,CStringGetTextDatum(name));
        if (p.physical_edges) {
            Datum labels[MAX_LABELS];
            int n=0;
            for (auto label:p.labels[SRC]) if (label) labels[n++]=CStringGetTextDatum(label);
            auto list=n ? construct_array(labels,n,TEXTOID,-1,false,'i') : construct_empty_array(TEXTOID);
            person.set("labels",TEXTARRAYOID,PointerGetDatum(list));
        }
        for (int i=0;i<p.nwrites;i++) person.property(p,p.writes[i]);
        person.insert();
        // Project the inserted slot directly. A re-scan here would require
        // changing command visibility inside the user's statement.
        if (result && p.ncols && (!p.limit.set || p.limit.literal)) {
            auto rel=person.target.rel;
            auto record=(UHeapTuple)person.row->tts_tuple;
            Projection project={};
            if (p.physical_edges) project.init(rel,false,base);
            else project.rel=rel;
            Reader reader;
            auto old=MemoryContextSwitchTo(result->context);
            result->size=1;
            result->rows=(Row*)palloc0(sizeof(Row));
            for (int i=0;i<p.ncols;i++) {
                Field field=p.out[i];
                int att=0;
                Oid type;
                if (field==SOURCE_OBJECT) type=JSONBOID;
                else if (field==SOURCE_LABELS) type=TEXTARRAYOID;
                else {
                    att=propertyAtt(rel,p,field);
                    type=TupleDescAttr(rel->rd_att,att-1)->atttypid;
                }
                auto a=TupleDescAttr(desc,i);
                if (a->attisdropped || a->atttypid!=type || (att && a->atttypmod>=0 &&
                    a->atttypmod!=TupleDescAttr(rel->rd_att,att-1)->atttypmod))
                    elog(ERROR,"pgadj: RETURN type mismatch at column %d",i+1);
                result->rows->data[i]=project.field(reader,record,field,att,&result->rows->missing[i]);
            }
            reader.close();
            MemoryContextSwitchTo(old);
        }
        person.target.close();
    }
};
