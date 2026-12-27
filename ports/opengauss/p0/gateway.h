// The only application-facing entry point. No SQL is generated from text.
extern "C" {
PG_FUNCTION_INFO_V1(p3_cypher);
PG_FUNCTION_INFO_V1(p4_cypher);
}

static void resolve_parameters(GraphPlan &p,Datum json)
{
    Oid type=3802; // jsonb
    Query params;
    params.run("SELECT key,jsonb_typeof(value),value::text FROM jsonb_each($1)",true,1,&type,&json);
    Input *inputs[]={&p.key,&p.peer,&p.value,&p.eid,&p.limit,&p.filter};
    for (auto input:inputs) {
        if (!input->param) continue;
        uint32 i=0;
        for (;i<params.count;i++) if (!strcmp(params.string(1,i),input->param)) break;
        if (i==params.count || strcmp(params.string(2,i),"number"))
            elog(ERROR,"pgadj: missing or non-integer parameter $%s",input->param);
        char *value=params.string(3,i), *end=nullptr;
        errno=0;
        input->literal=strtoll(value,&end,10);
        if (errno || end==value || *end)
            elog(ERROR,"pgadj: expected bigint for $%s",input->param);
    }
    params.clear();
    if (p.limit.set && p.limit.literal<0) elog(ERROR,"pgadj: negative LIMIT");
    if (p.eid.set && p.eid.literal<1) elog(ERROR,"pgadj: invalid eid");
}

static Result *execute_graph(FunctionCallInfo fcinfo,MemoryContext context,TupleDesc desc,bool physical)
{
    auto out=static_cast<Result*>(MemoryContextAllocZero(context,sizeof(Result)));
    out->context=context;
    if (SPI_connect(DestSPI,nullptr,nullptr)<0) elog(ERROR,"pgadj: SPI_connect failed");
    Oid type=25;
    Datum graph=PG_GETARG_DATUM(0);
    Query catalog;
    catalog.run("SELECT vertex_label,edge_label,rel_type::bigint FROM pgadj_p0.graph_mapping "
                "WHERE graph_name=$1",true,1,&type,&graph);
    if (catalog.count!=1) elog(ERROR,"pgadj: unknown graph");
    Mapping mapping={catalog.string(1),catalog.string(2),int(catalog.field(3).number),physical};
    GraphPlan p;
    og_bind(text_to_cstring(PG_GETARG_TEXT_P(1)),&mapping,&p);
    catalog.clear();
    if (desc->natts!=(p.ncols ? p.ncols : 1))
        elog(ERROR,"pgadj: RETURN column count differs from record definition");
    for (int i=0;i<desc->natts;i++)
        if (TupleDescAttr(desc,i)->atttypid!=INT8_TYPE || TupleDescAttr(desc,i)->attisdropped)
            elog(ERROR,"pgadj: expected bigint result columns");
    resolve_parameters(p,PG_GETARG_DATUM(2));
    out->plan=&p;
    out->limit=p.limit.set ? p.limit.literal : -1;
    if (p.action==READ_GRAPH) execute_read(p,mapping.reltype,*out);
    else execute_write(p,mapping.reltype,*out);
    out->finish();
    out->plan=nullptr;
    if (SPI_finish()<0) elog(ERROR,"pgadj: SPI_finish failed");
    return out;
}

static Datum cypher_entry(FunctionCallInfo fcinfo,bool physical)
{
    auto *rs=reinterpret_cast<ReturnSetInfo*>(fcinfo->resultinfo);
    if (!rs || rs->type!=T_ReturnSetInfo || !rs->expectedDesc || !(rs->allowedModes&SFRM_ValuePerCall))
        elog(ERROR,"pgadj: use FROM pgadj.cypher(...) AS t(... bigint)");
    if (!fcinfo->flinfo->fn_extra) {
        FuncCallContext *ctx=init_MultiFuncCall(fcinfo);
        ctx->tuple_desc=BlessTupleDesc(rs->expectedDesc);
        ctx->user_fctx=execute_graph(fcinfo,ctx->multi_call_memory_ctx,ctx->tuple_desc,physical);
    }
    FuncCallContext *ctx=per_MultiFuncCall(fcinfo);
    Result *out=static_cast<Result*>(ctx->user_fctx);
    if (ctx->call_cntr>=uint32(out->size)) {
        end_MultiFuncCall(fcinfo,ctx);
        rs->isDone=ExprEndResult;
        PG_RETURN_NULL();
    }
    Row &row=out->rows[ctx->call_cntr++];
    rs->isDone=ExprMultipleResult;
    auto tuple=heap_form_tuple(ctx->tuple_desc,row.data,row.missing);
    PG_RETURN_DATUM(heap_copy_tuple_as_datum(tuple,ctx->tuple_desc));
}

extern "C" Datum p3_cypher(PG_FUNCTION_ARGS) { return cypher_entry(fcinfo,false); }
extern "C" Datum p4_cypher(PG_FUNCTION_ARGS) { return cypher_entry(fcinfo,true); }
