/* JSONB is an input/output value, never the representation of a plan. */
#include "utils/json.h"
#include "utils/numeric.h"
static GV gx_value(JsonbIterator **it,JsonbIteratorToken token,JsonbValue *v)
{
    check_stack_depth();
    if(token==WJB_BEGIN_OBJECT){
        GV map=glist(GMAP,v->val.object.nPairs);
        map.l->names=gxnew(char *,map.l->cap);
        while((token=JsonbIteratorNext(it,v,false))!=WJB_END_OBJECT){
            int i=map.l->n;
            char *key;
            GV value;
            gxneed(token==WJB_KEY && i<map.l->cap,"expected map key");
            key=pnstrdup(v->val.string.val,v->val.string.len);
            token=JsonbIteratorNext(it,v,false);
            value=gx_value(it,token,v);
            /* Jsonb uses length-first order, Cypher compares sorted names. */
            while(i && strcmp(key,map.l->names[i-1])<0){
                map.l->names[i]=map.l->names[i-1];
                map.l->v[i]=map.l->v[i-1];
                i--;
            }
            map.l->names[i]=key;map.l->v[i]=value;map.l->n++;
        }
        return map;
    }
    if(token==WJB_BEGIN_ARRAY){
        GV a=glist(GLIST,4);
        while((token=JsonbIteratorNext(it,v,false))!=WJB_END_ARRAY)
            gappend(a.l,gx_value(it,token,v));
        return a;
    }
    gxneed(token==WJB_VALUE || token==WJB_ELEM,"expected scalar or list parameter");
    if(v->type==jbvNull) return gnull();
    if(v->type==jbvBool) return gbool(v->val.boolean);
    if(v->type==jbvString) return gtext(pnstrdup(v->val.string.val,v->val.string.len));
    if(v->type==jbvNumeric){
        char *str=DatumGetCString(DirectFunctionCall1(numeric_out,NumericGetDatum(v->val.numeric)));
        if(strchr(str,'.')) return greal(DatumGetFloat8(DirectFunctionCall1(numeric_float8,NumericGetDatum(v->val.numeric))));
        return gint(pg_strtoint64(str));
    }
    invalid("pgadj: unsupported parameter type");
    return gnull();
}

static void gx_params(GQuery *q,Jsonb *params)
{
    JsonbIterator *it=JsonbIteratorInit(&params->root);
    JsonbValue v;
    gxneed(JsonbIteratorNext(&it,&v,false)==WJB_BEGIN_OBJECT,"use a parameter map");
    while(JsonbIteratorNext(&it,&v,false)==WJB_KEY){
        int i=q->np++;
        JsonbIteratorToken token;
        gxneed(i<GX_SLOTS,"too many parameters");
        q->params[i]=pnstrdup(v.val.string.val,v.val.string.len);
        token=JsonbIteratorNext(&it,&v,false);
        q->param[i]=gx_value(&it,token,&v);
    }
}

static void gx_json(StringInfo out,GV v)
{
    check_stack_depth();
    switch(v.tag){
        case GNUL:appendStringInfoString(out,"null");break;
        case GBOOL:appendStringInfoString(out,v.i?"true":"false");break;
        case GINT:appendStringInfo(out,INT64_FORMAT,v.i);break;
        case GREAL:gxneed(isfinite(v.d),"non-finite JSON number");appendStringInfo(out,"%.17g",v.d);break;
        case GSPAN:escape_json(out,gs_format(v.span));break;
        case GTEMP:escape_json(out,gt_format(v.t));break;
        case GSTR:escape_json(out,v.s);break;
        case GMAP:
            appendStringInfoChar(out,'{');
            for(int i=0;i<v.l->n;i++){
                if(i) appendStringInfoChar(out,',');
                escape_json(out,v.l->names[i]);
                appendStringInfoChar(out,':');
                gx_json(out,v.l->v[i]);
            }
            appendStringInfoChar(out,'}');
            break;
        case GLIST:
            appendStringInfoChar(out,'[');
            for(int i=0;i<v.l->n;i++){
                if(i) appendStringInfoChar(out,',');
                gx_json(out,v.l->v[i]);
            }
            appendStringInfoChar(out,']');
            break;
        default:invalid("pgadj: RETURN scalar properties or lists");
    }
}

static Datum gx_jsonb(GV v)
{
    StringInfoData buf;
    initStringInfo(&buf);
    gx_json(&buf,v);
    return DirectFunctionCall1(jsonb_in,CStringGetDatum(buf.data));
}
