#pragma once

// Make the polymorphic argument type available to the backend's to_json
// formatter, including array elements, timestamps and numeric precision.
struct Projection {
    Relation rel;
    bool edge;
    const char *base;
    struct Link { int id; const char *name; Link *next; };
    Link *types;
    FmgrInfo *formats;
    int key,labels,source,target,type;

    void init(Relation r,bool relationship,const char *vertex) {
        rel=r;
        edge=relationship;
        base=vertex;
        if (edge) {
            source=graphAtt(r,"src",INT8OID);
            target=graphAtt(r,"dst",INT8OID);
            type=graphAtt(r,"rel_type",INT4OID);
        } else {
            key=graphAtt(r,"kid",INT8OID);
            labels=graphAtt(r,"labels",TEXTARRAYOID);
        }
    }
    const char *typeName(int id) {
        if (!types) visitTypes([&](const char *name,int code) {
            types=new(palloc(sizeof(Link))) Link{code,name,types};
        });
        for (auto t=types;t;t=t->next) if (t->id==id) return t->name;
        elog(ERROR,"pgadj: unknown relationship type %d",id);
        return nullptr;
    }
    Datum format(int i,Datum value) {
        if (!formats) formats=(FmgrInfo*)palloc0(rel->rd_att->natts*sizeof(FmgrInfo));
        auto &fn=formats[i];
        if (!fn.fn_oid) {
            auto a=TupleDescAttr(rel->rd_att,i);
            auto arg=makeNullConst(a->atttypid,a->atttypmod,a->attcollation);
            auto expr=makeFuncExpr(F_TO_JSON,JSONOID,list_make1(arg),InvalidOid,InvalidOid,COERCE_EXPLICIT_CALL);
            fmgr_info(F_TO_JSON,&fn);
            fmgr_info_set_expr((Node*)expr,&fn);
        }
        return FunctionCall1(&fn,value);
    }
    Datum object(Reader &reader,UHeapTuple row) {
        StringInfoData buf;
        initStringInfo(&buf);
        if (edge) {
            appendStringInfoString(&buf,"{\"kind\":\"edge\",\"type\":");
            escape_json(&buf,typeName(DatumGetInt32(required(rel,row,type))));
            int64 a=reader.word(DatumGetInt64(required(rel,row,source)),X1,2);
            int64 b=reader.word(DatumGetInt64(required(rel,row,target)),X1,2);
            appendStringInfo(&buf,",\"start\":" INT64_FORMAT ",\"end\":" INT64_FORMAT,a,b);
        } else {
            appendStringInfo(&buf,"{\"kind\":\"vertex\",\"key\":" INT64_FORMAT ",\"labels\":",
                             DatumGetInt64(required(rel,row,key)));
            appendStringInfoString(&buf,TextDatumGetCString(format(labels-1,required(rel,row,labels))));
        }
        appendStringInfoString(&buf,",\"properties\":{");
        bool first=true;
        for (int i=0;i<rel->rd_att->natts;i++) {
            auto a=TupleDescAttr(rel->rd_att,i);
            auto name=NameStr(a->attname);
            if (a->attisdropped || (edge ? i+1==source || i+1==target || i+1==type :
                i+1==key || i+1==labels || !strcmp(name,"x1ref"))) continue;
            bool missing;
            auto d=uheap_getattr(row,i+1,rel->rd_att,&missing);
            if (missing) continue;
            const char *json=TextDatumGetCString(format(i,d));
            if (!strcmp(json,"null")) continue;
            if (!first) appendStringInfoChar(&buf,',');
            first=false;
            escape_json(&buf,name);
            appendStringInfoChar(&buf,':');
            appendStringInfoString(&buf,json);
        }
        appendStringInfoString(&buf,"}}");
        return DirectFunctionCall1(jsonb_in,CStringGetDatum(buf.data));
    }
    Datum field(Reader &reader,UHeapTuple row,Field f,int att,bool *missing) {
        *missing=false;
        if (f==SOURCE_OBJECT || f==REL_OBJECT) return object(reader,row);
        if (f==TYPE_NAME) return CStringGetTextDatum(typeName(DatumGetInt32(required(rel,row,type))));
        if (f==SOURCE_LABELS) {
            auto array=DatumGetArrayTypeP(required(rel,row,labels));
            int count;
            Datum *values;
            bool *nulls;
            deconstruct_array(array,TEXTOID,-1,false,'i',&values,&nulls,&count);
            Datum *all=(Datum*)palloc((count+1)*sizeof(Datum));
            all[0]=CStringGetTextDatum(base);
            for (int i=0;i<count;i++) {
                if (nulls[i]) elog(ERROR,"pgadj: invalid vertex label");
                all[i+1]=values[i];
            }
            return PointerGetDatum(construct_array(all,count+1,TEXTOID,-1,false,'i'));
        }
        auto a=TupleDescAttr(rel->rd_att,att-1);
        Datum d=uheap_getattr(row,att,rel->rd_att,missing);
        if (*missing) return 0;
        if (a->attlen==-1) d=PointerGetDatum(PG_DETOAST_DATUM(d));
        return datumCopy(d,a->attbyval,a->attlen);
    }
};
