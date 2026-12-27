#pragma once

// Bind relation identities under a statement snapshot. Never cache a borrowed
// tuple descriptor or pass a pointer into a scan to the graph executor.
static Relation graphRelation(const char *name,LOCKMODE mode=AccessShareLock)
{
    Oid ns=get_namespace_oid("pgadj_p0",false);
    Oid oid=get_relname_relid(name,ns);
    if (!OidIsValid(oid)) elog(ERROR,"pgadj: missing relation %s",name);
    Relation r=relation_open(oid,mode);
    if (r->rd_tam_ops!=TableAmUstore || RELATION_IS_PARTITIONED(r) ||
        r->rd_rel->relkind!=RELKIND_RELATION || r->rd_rlsdesc)
        elog(ERROR,"pgadj: expected plain Ustore graph table %s without RLS",name);
    if (pg_namespace_aclcheck(ns,GetUserId(),ACL_USAGE)!=ACLCHECK_OK ||
        pg_class_aclcheck(oid,GetUserId(),ACL_SELECT)!=ACLCHECK_OK)
        ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                       errmsg("pgadj: cannot read graph table %s",name)));
    return r;
}

static int graphAtt(Relation r,const char *name,Oid type=InvalidOid)
{
    int att=get_attnum(RelationGetRelid(r),name);
    if (att<=0 || TupleDescAttr(r->rd_att,att-1)->attisdropped ||
        (type && TupleDescAttr(r->rd_att,att-1)->atttypid!=type))
        elog(ERROR,"pgadj: unmapped property %s",name);
    return att;
}

static Datum required(Relation rel,UHeapTuple tuple,int att)
{
    bool missing;
    Datum d=uheap_getattr(tuple,att,rel->rd_att,&missing);
    if (missing) elog(ERROR,"pgadj: null graph metadata");
    return d;
}

template<class F>
static void visitRows(Relation r,F visit,Snapshot view=GetActiveSnapshot())
{
    auto scan=tableam_scan_begin(r,view,0,nullptr);
    while (auto tuple=tableam_scan_getnexttuple(scan,ForwardScanDirection)) {
        CHECK_FOR_INTERRUPTS();
        visit((UHeapTuple)tuple);
    }
    tableam_scan_end(scan);
}

static Mapping graphMapping(Datum graph)
{
    Relation r=graphRelation("graph_mapping");
    int name=graphAtt(r,"graph_name",TEXTOID),vertex=graphAtt(r,"vertex_label",TEXTOID);
    int edge=graphAtt(r,"edge_label",TEXTOID),type=graphAtt(r,"rel_type",INT4OID);
    Mapping map={};
    bool configured=false;
    visitRows(r,[&](UHeapTuple t) {
        configured=true;
        if (!DatumGetBool(DirectFunctionCall2(texteq,graph,required(r,t,name)))) return;
        if (map.vertex) elog(ERROR,"pgadj: ambiguous graph");
        map={TextDatumGetCString(required(r,t,vertex)),TextDatumGetCString(required(r,t,edge)),
             DatumGetInt32(required(r,t,type))};
    });
    relation_close(r,AccessShareLock);
    // A singleton catalog row overrides the default graph completely.
    if (!configured && !strcmp(TextDatumGetCString(graph),"lb")) return {"V","R",7};
    if (!map.vertex) elog(ERROR,"pgadj: unknown graph");
    return map;
}

template<class F>
static void visitTypes(F visit)
{
    Relation r=graphRelation("relationship_types");
    int name=graphAtt(r,"type_name",TEXTOID),id=graphAtt(r,"type_id",INT4OID);
    visitRows(r,[&](UHeapTuple t) {
        visit(TextDatumGetCString(required(r,t,name)),DatumGetInt32(required(r,t,id)));
    });
    relation_close(r,AccessShareLock);
}
