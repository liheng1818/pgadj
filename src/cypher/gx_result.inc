/* Materialize only the requested PostgreSQL type at the API boundary. */
static Datum gout(GQuery *q,GV v,Oid type,bool *null)
{
    Oid elem;
    *null=!v.tag;
    if(*null) return (Datum)0;
    if(v.tag==GNODE || v.tag==GREL || v.tag==GPATH){
        const char *name=v.tag==GNODE?"vertex":v.tag==GREL?"relationship":"path";
        Oid ns=get_namespace_oid("pgadj",false);
        Oid expected=GetSysCacheOid2(TYPENAMENSP,Anum_pg_type_oid,
                                    CStringGetDatum(name),ObjectIdGetDatum(ns));
        Datum attrs[5];
        bool zs[5]={false};
        TupleDesc d;
        HeapTuple tuple;
        gxneed(type==expected,"expected pgadj.%s result",name);
        d=lookup_rowtype_tupdesc(type,-1);
        gxneed(d->natts==(v.tag==GNODE?3:v.tag==GREL?5:2),"graph type layout mismatch");
        /* Composite DDL can change a type's layout without changing its OID. */
        if(v.tag!=GPATH){
            static const Oid vertex_types[]={INT8OID,TEXTARRAYOID,JSONBOID};
            static const Oid rel_types[]={INT8OID,INT8OID,INT8OID,TEXTOID,JSONBOID};
            const Oid *types=v.tag==GNODE?vertex_types:rel_types;
            for(int i=0;i<d->natts;i++){
                Form_pg_attribute a=TupleDescAttr(d,i);
                gxneed(!a->attisdropped && a->atttypid==types[i],"graph type layout mismatch");
            }
        }
        if(v.tag==GNODE){
            attrs[0]=Int64GetDatum(v.i);
            attrs[1]=gout(q,ge_labels(q,v),TEXTARRAYOID,&zs[1]);
            attrs[2]=gx_jsonb(ge_properties(q,v));
        }else if(v.tag==GREL){
            attrs[0]=Int64GetDatum(v.e->id);
            attrs[1]=Int64GetDatum(v.e->src);
            attrs[2]=Int64GetDatum(v.e->dst);
            attrs[3]=CStringGetTextDatum(ge_type(q,v.e)->name);
            attrs[4]=gx_jsonb(ge_properties(q,v));
        }else{
            for(int i=0;i<2;i++)
                attrs[i]=gout(q,v.l->v[i],TupleDescAttr(d,i)->atttypid,zs+i);
        }
        tuple=heap_form_tuple(d,attrs,zs);
        ReleaseTupleDesc(d);
        return HeapTupleGetDatum(tuple);
    }
    if(v.tag==GSPAN && type==TEXTOID) return CStringGetTextDatum(gs_format(v.span));
    if(v.tag==GTEMP){
        GTemporal *t=v.t;
        if(type==TEXTOID) return CStringGetTextDatum(gt_format(t));
        if(type==JSONBOID) return gx_jsonb(v);
        gxneed(t->jd>=0 && t->jd<DATE_END_JULIAN,"date is outside PostgreSQL range");
        if(type==DATEOID && t->kind==GT_DATE) return DateADTGetDatum(t->jd-POSTGRES_EPOCH_JDATE);
        if(type==TIMEOID && t->kind==GT_LOCALTIME) return TimeADTGetDatum(t->ns/1000);
        gxneed(t->jd<TIMESTAMP_END_JULIAN,"timestamp is outside PostgreSQL range");
        if((type==TIMESTAMPOID && t->kind==GT_LOCALDT) ||
           (type==TIMESTAMPTZOID && t->kind==GT_DT))
        {
            Timestamp ts=(t->jd-POSTGRES_EPOCH_JDATE)*USECS_PER_DAY+
                         t->ns/1000-t->offset*USECS_PER_SEC;
            gxneed(IS_VALID_TIMESTAMP(ts),"timestamp is outside PostgreSQL range");
            return TimestampGetDatum(ts);
        }
    }
    if(type==JSONBOID) return gx_jsonb(v);
    if(type==INT4OID && v.tag==GINT)
        return DirectFunctionCall1(int84,Int64GetDatum(v.i));
    if(type==INT2OID && v.tag==GINT)
        return DirectFunctionCall1(int82,Int64GetDatum(v.i));
    if(type==NUMERICOID && gnum(v))
        return v.tag==GINT?DirectFunctionCall1(int8_numeric,Int64GetDatum(v.i)):
                          DirectFunctionCall1(float8_numeric,Float8GetDatum(v.d));
    if(type==FLOAT4OID && gnum(v))
        return DirectFunctionCall1(dtof,Float8GetDatum(gdbl(v)));
    if(type==INT8OID && v.tag==GINT) return Int64GetDatum(v.i);
    if(type==FLOAT8OID && gnum(v)) return Float8GetDatum(gdbl(v));
    if(type==BOOLOID && v.tag==GBOOL) return BoolGetDatum(v.i);
    if(type==TEXTOID && v.tag==GSTR) return CStringGetTextDatum(v.s);
    elem=get_element_type(type);
    if(v.tag==GLIST && OidIsValid(elem)){
        ArrayBuildState *state=NULL;
        for(int i=0;i<v.l->n;i++){
            bool z;
            Datum d=gout(q,v.l->v[i],elem,&z);
            state=accumArrayResult(state,d,z,elem,CurrentMemoryContext);
        }
        if(!state) return PointerGetDatum(construct_empty_array(elem));
        return makeArrayResult(state,CurrentMemoryContext);
    }
    if(v.tag==GLIST && type!=RECORDOID && type_is_rowtype(type)){
        TupleDesc desc=lookup_rowtype_tupdesc(type,-1);
        Datum *data=gxnew(Datum,desc->natts);
        bool *zs=gxnew(bool,desc->natts);
        HeapTuple tuple;
        gxneed(desc->natts==v.l->n,"record width mismatch");
        for(int j=0;j<desc->natts;j++){
            Form_pg_attribute a=TupleDescAttr(desc,j);
            gxneed(!a->attisdropped,"invalid composite result");
            data[j]=gout(q,v.l->v[j],a->atttypid,zs+j);
        }
        tuple=heap_form_tuple(desc,data,zs);
        ReleaseTupleDesc(desc);
        return HeapTupleGetDatum(tuple);
    }
    invalid("pgadj: result type mismatch, expected %s, value kind %d",format_type_be(type),v.tag);
    return (Datum)0;
}
/* An initial independent CALL is a scope barrier. Never import outer
 * symbols into an uncorrelated subquery or mutate the cached parser tree. */
static List *
gb_call(GQuery *q,List *outer)
{
    cypher_sub_query *sub=linitial(outer);
    cypher_return *ret;
    cypher_with *w;
    List *clauses;
    gxneed(sub->query && is_ag_node(llast(sub->query),cypher_return),"CALL requires RETURN");
    ret=llast(sub->query);
    gxneed(ret->op==SETOP_NONE,"set operation inside CALL is not supported");
    w=make_ag_node(cypher_with);
    w->items=ret->items;w->distinct=ret->distinct;w->order_by=ret->order_by;
    w->skip=ret->skip;w->limit=ret->limit;
    clauses=list_copy_head(sub->query,list_length(sub->query)-1);
    clauses=lappend(clauses,w);
    gop(q,"IndependentCall");
    return list_concat(clauses,list_copy_tail(outer,1));
}
static GOutput *
gb_branch(GQuery *q,List *clauses)
{
    int pos=0;
    List *stages=NIL;
    GOutput *out=NULL;
    check_stack_depth();
    q->ns=0;
    if(list_length(clauses)>1 && is_ag_node(linitial(clauses),cypher_sub_query))
        clauses=gb_call(q,clauses);
    gxneed(list_length(clauses)>=2 && list_length(clauses)<=GX_MAX && !llast(clauses) &&
           is_ag_node(list_nth(clauses,list_length(clauses)-2),cypher_return),"expected read query");
    if(list_length(clauses)==2 && ((cypher_return *)linitial(clauses))->op==SETOP_UNION){
        cypher_return *op=linitial(clauses);
        GOutput *inputs[2];
        GStage *s=gxnew(GStage,1);
        MemoryContext old;
        inputs[0]=gb_branch(q,lappend(list_copy(op->larg),NULL));
        inputs[1]=gb_branch(q,lappend(list_copy(op->rarg),NULL));
        s->n=s->nout=q->desc->natts;s->limit=-1;
        s->distinct=!op->all_or_distinct;
        s->cols=gxnew(GColumn,s->n);
        for(int j=0;j<s->n;j++){
            char *name=inputs[0]->stage->cols[j].name;
            gxneed(gxstr(name,inputs[1]->stage->cols[j].name),"UNION column mismatch");
            s->cols[j].slot=j;s->cols[j].name=name;
        }
        out=gxnew(GOutput,1);
        out->ctx=AllocSetContextCreate(q->root,"pgadj union",ALLOCSET_DEFAULT_SIZES);
        old=MemoryContextSwitchTo(out->ctx);
        out->cap=32;out->rows=gxnew(GRow *,32);out->stage=s;
        if(s->distinct){
            out->nbuckets=1024;out->buckets=gxnew(GGroup *,out->nbuckets);
        }
        for(int i=0;i<2;i++){
            for(int k=0;k<inputs[i]->n;k++){
                bool fresh=true;
                GV *v=inputs[i]->rows[k]->v;
                gcheck(q);
                if(s->distinct) ggroup(q,out,v,&fresh);
                if(fresh) gready(q,out,v);
            }
            MemoryContextDelete(inputs[i]->ctx);
        }
        MemoryContextSwitchTo(old);
        gop(q,s->distinct?"UnionDistinct":"UnionAll");
        return out;
    }
    while(pos<list_length(clauses)-1)
        stages=lappend(stages,gbstage(q,clauses,&pos));
    gxneed(((GStage *)llast(stages))->nout==q->desc->natts,"result column count mismatch");
    gd_plan(q,stages);
    for(int i=0;i<list_length(stages);i++){
        GStage *s=list_nth(stages,i);
        GStage *next=i+1<list_length(stages)?list_nth(stages,i+1):NULL;
        if(next && gf_fusible(s,next)){
            out=grun_pair(q,s,out,next);
            i++;
        }else out=grun(q,s,out);
    }
    return out;
}
static void gx_run_write(Datum *,TupleTableSlot *,GInfo *,GQuery *,List *);

static bool gx_mutating(List *clauses)
{
    ListCell *cell;
    foreach(cell,clauses){
        Node *n=lfirst(cell);
        if(n && (is_ag_node(n,cypher_create) || is_ag_node(n,cypher_merge) ||
                 is_ag_node(n,cypher_set) || is_ag_node(n,cypher_delete))) return true;
    }
    return false;
}

GQuery *gx_execute(Datum *a,TupleDesc desc,GInfo *info,bool unified,bool *writing)
{
    GQuery *q=gxnew(GQuery,1);
    List *clauses;
    admin_only();
    q->root=CurrentMemoryContext;
    q->tmp=AllocSetContextCreate(q->root,"pgadj row",ALLOCSET_DEFAULT_SIZES);
    q->info=info;q->desc=desc;
    initStringInfo(&q->ops);initStringInfo(&q->choices);
    gxneed(VARSIZE_ANY_EXHDR(DatumGetTextPP(a[1]))<=65536,"Cypher too large");
    clauses=gp_parse(TextDatumGetCString(a[1]),q);
    if(unified){
        *writing=gx_mutating(clauses);
        if(*writing){
            gx_run_write(a,NULL,info,q,clauses);
            return q;
        }
        gx_params(q,DatumGetJsonbP(a[2]));
    }else{
        gparams(q,a[2],a[3],INT8OID);
        gparams(q,a[4],a[5],TEXTOID);
    }
    gmodel(q,a[0]);
    q->out=gb_branch(q,clauses);
    info->ops=q->ops.data;info->choices=q->choices.data;
    /* Entity projection can fetch heap attributes until EndCustomScan. */
    return q;
}
bool gx_next(GQuery *q,TupleTableSlot *slot)
{
    GRow *row;
    MemoryContext old;
    if(!q->out){
        if(q->at==q->ntuples) return false;
        heap_deform_tuple(q->tuples[q->at++],q->desc,slot->tts_values,slot->tts_isnull);
        q->info->returned++;
        return true;
    }
    if(q->at==q->out->n) return false;
    row=q->out->rows[q->at++];
    MemoryContextReset(q->tmp);
    old=MemoryContextSwitchTo(q->tmp);
    for(int i=0;i<q->desc->natts;i++)
        slot->tts_values[i]=gout(q,row->v[i],TupleDescAttr(q->desc,i)->atttypid,&slot->tts_isnull[i]);
    MemoryContextSwitchTo(old);
    q->info->returned++;
    return true;
}
/* EXPLAIN runs before EndCustomScan, while entity reads still own the gate. */
void gx_explain_stats(GQuery *q,ExpandStats *stats)
{
    if(q && q->db) gx_read_stats(q->db,stats);
}
void gx_end(GQuery *q)
{
    if(q->db) gx_close(q->db);
}
