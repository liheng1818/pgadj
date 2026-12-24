/* Neither query arguments nor results pass through a JSON representation.
 * Heterogeneous list elements use a typed PostgreSQL composite. */
static Datum gout(GV v,Oid type,bool *null)
{
    Oid elem;
    *null=!v.tag;
    if(*null) return (Datum)0;
    if(type==INT8OID && v.tag==GINT) return Int64GetDatum(v.i);
    if(type==FLOAT8OID && gnum(v)) return Float8GetDatum(gdbl(v));
    if(type==BOOLOID && v.tag==GBOOL) return BoolGetDatum(v.i);
    if(type==TEXTOID && v.tag==GSTR) return CStringGetTextDatum(v.s);
    elem=get_element_type(type);
    if(v.tag==GLIST && OidIsValid(elem)){
        ArrayBuildState *state=NULL;
        for(int i=0;i<v.l->n;i++){
            bool z;
            Datum d=gout(v.l->v[i],elem,&z);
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
            data[j]=gout(v.l->v[j],a->atttypid,zs+j);
        }
        tuple=heap_form_tuple(desc,data,zs);
        ReleaseTupleDesc(desc);
        return HeapTupleGetDatum(tuple);
    }
    invalid("pgadj: result type mismatch, expected %s, value kind %d",format_type_be(type),v.tag);
    return (Datum)0;
}
GQuery *gx_execute(Datum *a,TupleDesc desc,GInfo *info)
{
    GQuery *q=gxnew(GQuery,1);
    List *clauses;
    int pos=0;
    List *stages=NIL;
    ListCell *cell;
    admin_only();
    q->root=CurrentMemoryContext;
    q->tmp=AllocSetContextCreate(q->root,"pgadj row",ALLOCSET_DEFAULT_SIZES);
    q->info=info;q->desc=desc;
    initStringInfo(&q->ops);initStringInfo(&q->choices);
    gxneed(VARSIZE_ANY_EXHDR(DatumGetTextPP(a[1]))<=65536,"Cypher too large");
    clauses=parse_cypher(TextDatumGetCString(a[1]));
    gxneed(list_length(clauses)>=2 && list_length(clauses)<=GX_MAX && !llast(clauses) &&
           is_ag_node(list_nth(clauses,list_length(clauses)-2),cypher_return),"expected read query");
    gparams(q,a[2],a[3],INT8OID);gparams(q,a[4],a[5],TEXTOID);
    gmodel(q,a[0]);
    while(pos<list_length(clauses)-1)
        stages=lappend(stages,gbstage(q,clauses,&pos));
    gxneed(((GStage *)llast(stages))->n==desc->natts,"result column count mismatch");
    foreach(cell,stages) q->out=grun(q,lfirst(cell),q->out);
    info->ops=q->ops.data;info->choices=q->choices.data;
    gx_close(q->db);q->db=NULL;
    return q;
}
bool gx_next(GQuery *q,TupleTableSlot *slot)
{
    GRow *row;
    MemoryContext old;
    if(q->at==q->out->n) return false;
    row=q->out->rows[q->at++];
    MemoryContextReset(q->tmp);
    old=MemoryContextSwitchTo(q->tmp);
    for(int i=0;i<q->desc->natts;i++)
        slot->tts_values[i]=gout(row->v[i],TupleDescAttr(q->desc,i)->atttypid,&slot->tts_isnull[i]);
    MemoryContextSwitchTo(old);
    q->info->returned++;
    return true;
}
void gx_end(GQuery *q)
{
    if(q->db) gx_close(q->db);
}
