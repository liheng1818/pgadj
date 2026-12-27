#pragma once
static const char *jsonText(JsonbValue &v)
{
    auto json=JsonbValueToJsonb(&v);
    return DatumGetCString(DirectFunctionCall1(jsonb_out,JsonbGetDatum(json)));
}

static void resolve_parameters(GraphPlan &p,Datum json)
{
    auto params=DatumGetJsonb(json);
    if (!JB_ROOT_IS_OBJECT(params)) elog(ERROR,"pgadj: expected an object of parameters");
    auto lookup=[&](const char *name) {
        JsonbValue key={};
        key.type=jbvString;
        key.string.val=const_cast<char*>(name);
        key.string.len=strlen(name);
        uint32 low=0;
        auto v=findJsonbValueFromSuperHeader(VARDATA(params),JB_FOBJECT,&low,&key);
        if (!v) elog(ERROR,"pgadj: missing parameter $%s",name);
        return v;
    };
    auto resolve=[&](Input &v) {
        if (!v.param) return;
        auto value=lookup(v.param);
        v.null_value=value->type==jbvNull;
        if (!v.null_value) {
            v.json=jsonText(*value);
            v.text=value->type==jbvString ? pnstrdup(value->string.val,value->string.len) : v.json;
        }
    };
    if (p.native) {
        for (int i=0;i<p.ntests;i++) resolve(p.tests[i].input);
        for (int i=0;i<p.nwrites;i++) resolve(p.writes[i].input);
    }
    Input *inputs[]={&p.key,&p.peer,&p.value,&p.eid,&p.limit,&p.filter};
    for (auto input:inputs) {
        if (!input->param || (p.native && input==&p.value)) continue;
        auto v=lookup(input->param);
        if (p.physical_edges && input==&p.value && v->type==jbvNull) {
            p.native=1;
            p.writes[0].input.null_value=1;
            continue;
        }
        if (v->type!=jbvNumeric) elog(ERROR,"pgadj: missing or non-integer parameter $%s",input->param);
        const char *value=jsonText(*v);
        char *end=nullptr;
        errno=0;
        input->literal=strtoll(value,&end,10);
        if (errno || end==value || *end) elog(ERROR,"pgadj: expected bigint for $%s",input->param);
    }
    if (p.limit.set && p.limit.literal<0) elog(ERROR,"pgadj: negative LIMIT");
    if (p.eid.set && p.eid.literal<1) elog(ERROR,"pgadj: invalid eid");
}
