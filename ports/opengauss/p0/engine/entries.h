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
    PG_RETURN_INT64(storeBlock(img,ref,GetActiveSnapshot()));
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

Datum p13_edge_type(PG_FUNCTION_ARGS) { return edgeTypeAt(fcinfo); }

}

extern "C" {
PG_FUNCTION_INFO_V1(pgadj_maintain_dense);
Datum pgadj_maintain_dense(PG_FUNCTION_ARGS)
{
    PG_RETURN_INT32(maintainVertex(PG_GETARG_INT64(0)));
}
}
