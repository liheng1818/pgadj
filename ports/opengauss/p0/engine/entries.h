#pragma once
extern "C" {
PG_FUNCTION_INFO_V1(p13_arcs);
PG_FUNCTION_INFO_V1(p13_counts);
PG_FUNCTION_INFO_V1(p13_refs);
PG_FUNCTION_INFO_V1(p13_neighbors);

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
