#pragma once
extern "C" {
PG_FUNCTION_INFO_V1(p13_image);
PG_FUNCTION_INFO_V1(p13_shard);
PG_FUNCTION_INFO_V1(p13_order);
PG_FUNCTION_INFO_V1(p13_slice);
PG_FUNCTION_INFO_V1(p13_arcs);
PG_FUNCTION_INFO_V1(p13_counts);
PG_FUNCTION_INFO_V1(p13_refs);
PG_FUNCTION_INFO_V1(p13_neighbors);

Datum p13_image(PG_FUNCTION_ARGS)
{
    DenseBlock block={};
    block.w[0]=PG_GETARG_INT32(0);
    block.w[1]=PG_GETARG_INT64(1);
    block.w[2]=PG_GETARG_INT32(2);
    PG_RETURN_ARRAYTYPE_P(imageArray(block));
}

Datum p13_shard(PG_FUNCTION_ARGS)
{
    DenseBlock block;
    readImage(PG_GETARG_ARRAYTYPE_P(0),block);
    editShard(block,PG_GETARG_INT64(1),PG_GETARG_INT64(2),PG_GETARG_BOOL(3));
    PG_RETURN_ARRAYTYPE_P(imageArray(block));
}

Datum p13_order(PG_FUNCTION_ARGS)
{
    int64 packed=PG_GETARG_INT64(1);
    int64 dir=peerRef(packed)==PG_GETARG_INT64(0) ? 1 : PG_GETARG_INT64(2)>0 ? 0 : 2;
    PG_RETURN_INT64((dir<<STORE_SHIFT) | (uint64(packed)&TID_MASK));
}

Datum p13_slice(PG_FUNCTION_ARGS)
{
    int lo=PG_GETARG_INT32(1),hi=PG_GETARG_INT32(2);
    PG_RETURN_ARRAYTYPE_P(array_get_slice(PG_GETARG_ARRAYTYPE_P(0),1,&hi,&lo,-1,8,true,'d'));
}

Datum p13_arcs(PG_FUNCTION_ARGS)
{
    PG_RETURN_ARRAYTYPE_P(scanWords(PG_GETARG_INT64(0),PG_GETARG_INT32(1),PG_GETARG_INT32(2),DenseCursor::ARCS));
}
Datum p13_counts(PG_FUNCTION_ARGS)
{
    PG_RETURN_ARRAYTYPE_P(scanWords(PG_GETARG_INT64(0),PG_GETARG_INT32(1),0,DenseCursor::COUNTS));
}
Datum p13_refs(PG_FUNCTION_ARGS)
{
    PG_RETURN_ARRAYTYPE_P(scanWords(PG_GETARG_INT64(0),-1,0,DenseCursor::REFS));
}
Datum p13_neighbors(PG_FUNCTION_ARGS)
{
    return nextNeighbor(fcinfo,true);
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p13_put_block);
Datum p13_put_block(PG_FUNCTION_ARGS)
{
    checkGraphWriter();
    DenseBlock img;
    readImage(PG_GETARG_ARRAYTYPE_P(0),img);
    int64 ref=PG_GETARG_INT64(1);
    if (img.w[0]<INTERNAL || img.w[0]>-1 || kind(img.w[1])!=X1)
        elog(ERROR,"pgadj: invalid Dense image");
    if (ref && (kind(ref)!=Dense || img.tag()==BRANCH))
        elog(ERROR,"pgadj: invalid Dense update");
    auto rel=graphRelation("dense",RowExclusiveLock);
    if (pg_class_aclcheck(RelationGetRelid(rel),GetUserId(),ref ? ACL_UPDATE : ACL_INSERT)!=ACLCHECK_OK)
        ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),errmsg("pgadj: cannot write Dense")));
    if (rel->rd_att->natts!=128) elog(ERROR,"pgadj: unexpected Dense width");
    graphDml::WriteTarget target={};
    target.open(rel);
    auto row=target.slot();
    for (int i=0;i<128;i++) {
        auto attr=TupleDescAttr(rel->rd_att,i);
        if (attr->attisdropped || attr->atttypid!=INT8OID || !attr->attnotnull)
            elog(ERROR,"pgadj: unexpected Dense column");
        row->tts_values[i]=Int64GetDatum(img.w[i]);
        row->tts_isnull[i]=false;
    }
    ExecStoreVirtualTuple(row);
    if (!ref) ExecSimpleRelationInsert(target.estate,row,&target.part);
    else {
        auto tid=position(ref);
        auto old=target.slot();
        if (!graphDml::getTid(rel,tid,old)) elog(ERROR,"pgadj: missing Dense block");
        graphDml::lockTuple(target,tid);
        auto word=[&](int i) {
            bool missing;
            Datum v=tableam_tslot_getattr(old,i+1,&missing);
            if (missing) elog(ERROR,"pgadj: null Dense column");
            return DatumGetInt64(v);
        };
        int64 tag=word(0);
        bool headChange=(tag==SHARD || tag==TREE) && (img.tag()==SHARD || img.tag()==TREE);
        if ((tag!=img.tag() && !headChange) || word(1)!=img.w[1] || word(2)!=img.w[2] || word(4)!=img.w[4])
            elog(ERROR,"pgadj: stale Dense owner, type or ordinal");
        graphDml::update(target,old,row);
    }
    auto actual=target.finish(row);
    int64 result=(int64(Dense)<<STORE_SHIFT) | (int64(ItemPointerGetBlockNumber(actual))<<BLOCK_SHIFT)
                 | ItemPointerGetOffsetNumber(actual);
    if (ref && result!=ref) elog(ERROR,"pgadj: Dense shard moved");
    PG_RETURN_INT64(result);
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p13_create_person);
Datum p13_create_person(PG_FUNCTION_ARGS)
{
    checkGraphWriter();
    int64 key=PG_GETARG_INT64(0);
    lockKey(key,false);
    VertexInsert vertices={};
    GraphPlan empty={};
    vertices.create(empty,key,text_to_cstring(PG_GETARG_TEXT_P(1)),PG_GETARG_INT32(2));
    PG_RETURN_BOOL(true);
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p13_edge_type);
PG_FUNCTION_INFO_V1(p13_eid_type);
Datum p13_edge_type(PG_FUNCTION_ARGS) { return edgeTypeAt(fcinfo,true); }
Datum p13_eid_type(PG_FUNCTION_ARGS) { return edgeTypeAt(fcinfo,false); }
}
