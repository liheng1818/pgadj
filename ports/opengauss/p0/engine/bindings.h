#pragma once

struct Endpoint {
    int64 key,x;
    UHeapTuple row;
};

static bool byKey(Relation r,int64 key,Endpoint &out,Snapshot view,const Filter *filter=nullptr)
{
    IndexAccess path={};
    if (!path.open(r,graphAtt(r,"kid",INT8OID),2,Int64GetDatum(key),view))
        elog(ERROR,"pgadj: missing vertex UBTree");
    path.seek(Int64GetDatum(key));
    auto row=path.next();
    bool found=row && (!filter || filter->accepts(r,row));
    if (found) {
        out={key,DatumGetInt64(required(r,row,graphAtt(r,"x1ref",INT8OID))),UHeapCopyTuple(row)};
        if (kind(out.x)!=X1) changedBinding();
    }
    path.close();
    return found;
}

// Resolve a property predicate to at most one business key. No physical
// reference escapes the candidate scan. Recheck conditions after locking.
static bool resolveEndpoint(Relation r,Input &key,const Filter &filter)
{
    if (key.set) return true;
    if (!filter.count) elog(ERROR,"pgadj: write needs a kid or unique endpoint predicate");
    if (filter.empty) return false;
    int att=graphAtt(r,"kid",INT8OID);
    auto take=[&](UHeapTuple row) {
        if (!filter.accepts(r,row)) return;
        if (key.set) elog(ERROR,"pgadj: ambiguous write endpoint");
        key.literal=DatumGetInt64(required(r,row,att));
        key.set=1;
    };
    IndexAccess path={};
    if (path.start(r,filter)) {
        while (auto row=path.next()) { CHECK_FOR_INTERRUPTS(); take(row); }
        path.close();
    } else visitRows(r,take);
    return key.set;
}

// First use of a new type serializes dictionary insertions only. Holding
// this relation lock through commit makes max+1 safe across a lock wait.
static int relationshipType(const char *name,bool allocate,const Mapping &map)
{
    int found=-1,highest=map.reltype;
    auto lookup=[&](LOCKMODE mode) {
        auto rel=graphRelation("relationship_types",mode);
        int label=graphAtt(rel,"type_name",TEXTOID),id=graphAtt(rel,"type_id",INT4OID);
        visitRows(rel,[&](UHeapTuple row) {
            int value=DatumGetInt32(required(rel,row,id));
            if (value>highest) highest=value;
            if (!strcmp(name,TextDatumGetCString(required(rel,row,label)))) found=value;
        },GetLatestSnapshot());
        relation_close(rel,mode==AccessShareLock ? AccessShareLock : NoLock);
    };
    lookup(AccessShareLock);
    if (found>=0 || !allocate) return found;
    lookup(ShareRowExclusiveLock);
    if (found>=0) return found;
    found=!strcmp(map.relation,name) ? map.reltype : highest+1;
    if (found>65535) elog(ERROR,"pgadj: relationship type limit reached");
    InsertRow type={};
    type.open("relationship_types");
    type.set("type_name",TEXTOID,CStringGetTextDatum(name));
    type.set("type_id",INT4OID,Int32GetDatum(found));
    type.insert();
    type.target.close();
    return found;
}

static void lockPair(int64 src,int64 dst,bool creating)
{
    lockKey(Min(src,dst),true);
    if (src!=dst) lockKey(Max(src,dst),true);
    lockParts(-1-int32(uint64(src)&0x3fffffff),int32(uint64(dst)&0x7fffffff),creating);
}

static void verifyEdge(Relation rel,UHeapTuple row,int64 s,int64 d,int type)
{
    if (DatumGetInt64(required(rel,row,graphAtt(rel,"src",INT8OID)))!=s ||
        DatumGetInt64(required(rel,row,graphAtt(rel,"dst",INT8OID)))!=d ||
        DatumGetInt32(required(rel,row,graphAtt(rel,"rel_type",INT4OID)))!=type) changedBinding();
}

static void assignProperties(Change &change,const GraphPlan &p)
{
    for (int i=p.merge_keys;i<p.nwrites;i++) {
        auto &b=p.writes[i];
        int a=propertyAtt(change.rel,p,b.field)-1;
        auto attr=TupleDescAttr(change.rel->rd_att,a);
        change.row->tts_values[a]=b.input.null_value ? 0 :
            typedInput(attr->atttypid,b.input,attr->atttypmod);
        change.row->tts_isnull[a]=b.input.null_value;
    }
    if (!p.edit_count) return;
    int a=graphAtt(change.rel,"labels",TEXTARRAYOID)-1;
    auto old=DatumGetArrayTypeP(required(change.rel,change.before(),a+1));
    Datum *values;
    bool *nulls;
    int n=0;
    deconstruct_array(old,TEXTOID,-1,false,'i',&values,&nulls,&n);
    Items<const char*> labels={};
    for (int i=0;i<n;i++) {
        if (nulls[i]) elog(ERROR,"pgadj: null label");
        auto value=TextDatumGetCString(values[i]);
        bool drop=false;
        if (p.remove_labels)
            for (int j=0;j<p.edit_count;j++) if (!strcmp(value,p.edited[j])) drop=true;
        if (!drop) labels.add(value);
    }
    if (!p.remove_labels) for (int i=0;i<p.edit_count;i++) labels.add(p.edited[i]);
    labels.sort([](const char *a,const char *b){return strcmp(a,b)<0;});
    auto items=(Datum*)palloc((labels.n+1)*sizeof(Datum));
    int m=0;
    for (int i=0;i<labels.n;i++)
        if (!i || strcmp(labels.v[i-1],labels.v[i])) items[m++]=CStringGetTextDatum(labels.v[i]);
    change.row->tts_values[a]=PointerGetDatum(m ? construct_array(items,m,TEXTOID,-1,false,'i')
                                              : construct_empty_array(TEXTOID));
    change.row->tts_isnull[a]=false;
}
