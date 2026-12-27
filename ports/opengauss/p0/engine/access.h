#pragma once

static Datum typedInput(Oid type,const Input &input,int32 typmod=-1)
{
    Oid inputOid,param;
    getTypeInputInfo(type,&inputOid,&param);
    if (input.json && input.json[0]=='[' && OidIsValid(get_element_type(type))) {
        Oid elem=get_element_type(type);
        auto json=DatumGetJsonb(DirectFunctionCall1(jsonb_in,CStringGetDatum(input.json)));
        auto iter=JsonbIteratorInit(VARDATA(json));
        JsonbValue v;
        JsonbIteratorNext(&iter,&v,true);
        int n=v.array.nElems,lower=1;
        if (!n) return PointerGetDatum(construct_empty_array(elem));
        auto values=(Datum*)palloc0(sizeof(Datum)*n);
        auto missing=(bool*)palloc0(n*sizeof(bool));
        int16 len;
        bool byval;
        char align;
        get_typlenbyvalalign(elem,&len,&byval,&align);
        getTypeInputInfo(elem,&inputOid,&param);
        for (int i=0;i<n;i++) {
            if (JsonbIteratorNext(&iter,&v,true)!=WJB_ELEM) elog(ERROR,"pgadj: malformed array");
            if ((missing[i]=v.type==jbvNull)) continue;
            const char *str=v.type==jbvString ? pnstrdup(v.string.val,v.string.len) : jsonText(v);
            values[i]=OidInputFunctionCall(inputOid,const_cast<char*>(str),param,typmod);
        }
        return PointerGetDatum(construct_md_array(values,missing,1,&n,&lower,elem,len,byval,align));
    }
    const char *value=input.json && (type==JSONBOID || type==JSONOID) ? input.json : input.text;
    if (!value) value=psprintf(INT64_FORMAT,input.literal);
    return OidInputFunctionCall(inputOid,const_cast<char*>(value),param,typmod);
}

static int propertyAtt(Relation r,const GraphPlan &g,Field field)
{
    if (field==SOURCE_KEY || field==PEER_KEY) return graphAtt(r,"kid",INT8OID);
    if (field==SOURCE_TS || field==REL_TS) return graphAtt(r,"ts",INT8OID);
    if (field<EXTRA || field>=EXTRA+g.nprops) elog(ERROR,"pgadj: invalid property slot");
    return graphAtt(r,g.props[field-EXTRA].name);
}

struct Filter {
    struct Test {
        int att,cmp;
        Oid type,collation;
        Datum arg;
        TypeCacheEntry *cache;
    } tests[MAX_PROPS];
    int count,nlabels,labelsAtt;
    Datum labels[MAX_LABELS];
    bool empty;

    void bind(Relation r,const GraphPlan &g,const Owner *owners=nullptr,Owner target=SRC) {
        if (target!=REL) for (int i=0;i<g.nlabels[target];++i) if (g.labels[target][i]) {
            labelsAtt=graphAtt(r,"labels",TEXTARRAYOID);
            labels[nlabels++]=CStringGetTextDatum(g.labels[target][i]);
        }
        for (int i=0;i<g.ntests;i++) {
            auto &b=g.tests[i];
            if (owners && owners[b.field]!=target) continue;
            Test &t=tests[count++];
            t.att=propertyAtt(r,g,b.field);
            auto a=TupleDescAttr(r->rd_att,t.att-1);
            t.type=a->atttypid;
            t.collation=a->attcollation;
            t.cmp=b.compare;
            if (t.cmp>=7) continue;
            if (b.input.null_value) { empty=true; continue; }
            t.arg=typedInput(t.type,b.input);
            t.cache=lookup_type_cache(t.type,TYPECACHE_CMP_PROC_FINFO|TYPECACHE_BTREE_OPFAMILY);
            if (!OidIsValid(t.cache->cmp_proc)) elog(ERROR,"pgadj: no comparison for type %u",t.type);
        }
    }

    bool accepts(Relation r,UHeapTuple row) const {
        if (empty) return false;
        for (int i=0;i<count;i++) {
            const auto &t=tests[i];
            bool missing;
            auto v=uheap_getattr(row,t.att,r->rd_att,&missing);
            if (t.cmp>=7) {
                if (missing!=(t.cmp==7)) return false;
            } else {
                if (missing) return false;
                int diff=DatumGetInt32(FunctionCall2Coll(&t.cache->cmp_proc_finfo,t.collation,v,t.arg));
                if (!(t.cmp & (diff<0 ? 1 : diff>0 ? 4 : 2))) return false;
            }
        }
        if (nlabels) {
            Datum *items;
            bool *nulls;
            int n;
            auto list=DatumGetArrayTypeP(required(r,row,labelsAtt));
            deconstruct_array(list,TEXTOID,-1,false,'i',&items,&nulls,&n);
            for (int i=0;i<nlabels;i++) {
                int j=0;
                for (;j<n;j++)
                    if (!nulls[j] && DatumGetBool(DirectFunctionCall2(texteq,items[j],labels[i]))) break;
                if (j==n) return false;
            }
        }
        return true;
    }
};

// Select an ordinary, ready UBTree with compatible leading operator and
// collation. Partial or expression indexes cannot prove the predicate here.
struct IndexAccess {
    Relation index;
    IndexScanDesc scan;
    ScanKeyData key;

    bool open(Relation r,int att,int cmp,Datum value,Snapshot view=GetActiveSnapshot()) {
        static const int strategy[]={0,1,3,2,5,0,4};
        if (cmp<=0 || cmp>6 || !strategy[cmp]) return false;
        auto a=TupleDescAttr(r->rd_att,att-1);
        auto cache=lookup_type_cache(a->atttypid,TYPECACHE_BTREE_OPFAMILY);
        List *ids=RelationGetIndexList(r);
        ListCell *cell;
        foreach(cell,ids) {
            auto idx=index_open(lfirst_oid(cell),AccessShareLock);
            if (idx->rd_rel->relam==UBTREE_AM_OID && IndexIsValid(idx->rd_index) &&
                idx->rd_index->indkey.values[0]==att && idx->rd_indcollation[0]==a->attcollation &&
                !RelationGetIndexPredicate(idx) && !RelationGetIndexExpressions(idx)) {
                Oid input=idx->rd_opcintype[0];
                Oid op=get_opfamily_member(idx->rd_opfamily[0],input,input,strategy[cmp]);
                if (op && cache->btree_opf &&
                    op==get_opfamily_member(cache->btree_opf,input,input,strategy[cmp])) {
                    index=idx;
                    ScanKeyEntryInitialize(&key,0,1,strategy[cmp],InvalidOid,a->attcollation,
                                           get_opcode(op),value);
                    scan=index_beginscan(r,index,view,1,0);
                    list_free(ids);
                    return true;
                }
            }
            index_close(idx,AccessShareLock);
        }
        list_free(ids);
        return false;
    }
    bool start(Relation r,const Filter &filter) {
        if (filter.empty) return false;
        for (int pass=0;pass<2;pass++) {
            for (int j=0;j<filter.count;j++) {
                auto &t=filter.tests[j];
                if ((t.cmp==2)!=(pass==0)) continue;
                if (open(r,t.att,t.cmp,t.arg)) { seek(t.arg); return true; }
            }
        }
        return false;
    }
    void seek(Datum value) {
        key.sk_argument=value;
        index_rescan(scan,&key,1,nullptr,0);
    }
    UHeapTuple next() { return (UHeapTuple)index_getnext(scan,ForwardScanDirection); }
    void close() {
        if (index) {
            index_endscan(scan);
            index_close(index,AccessShareLock);
        }
    }
};
