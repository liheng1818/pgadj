/* Load mappings under the statement snapshot. No SPI, model names never
 * become SQL identifiers or executable source text. */
static GField *gfield(GQuery *q,const char *key)
{
    for(int i=0;i<q->nfields;i++)
        if(gxstr(q->fields[i].name,key)) return &q->fields[i];
    return NULL;
}
static GLabel *glabel(GQuery *q,const char *name)
{
    if(!name) return NULL;
    for(int i=0;i<q->nlabels;i++)
        if(gxstr(q->labels[i].name,name)) return &q->labels[i];
    invalid("pgadj: unknown node label %s",name);
    return NULL;
}
static void gparams(GQuery *q,Datum names_,Datum values,Oid type)
{
    Datum *ks,*vs;
    bool *kn,*vn;
    int n,m;
    deconstruct_array_builtin(DatumGetArrayTypeP(names_),TEXTOID,&ks,&kn,&n);
    if(type==INT8OID) deconstruct_array(DatumGetArrayTypeP(values),type,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE,&vs,&vn,&m);
    else deconstruct_array_builtin(DatumGetArrayTypeP(values),type,&vs,&vn,&m);
    gxneed(n==m && n+q->np<=GX_SLOTS,"parameter count mismatch");
    for(int i=0;i<n;i++){
        int j=q->np++;
        gxneed(!kn[i],"null parameter name");
        q->params[j]=TextDatumGetCString(ks[i]);
        for(int k=0;k<j;k++) gxneed(!gxstr(q->params[k],q->params[j]),"duplicate parameter");
        if(!vn[i]) q->param[j]=type==INT8OID?gint(DatumGetInt64(vs[i])):gtext(TextDatumGetCString(vs[i]));
    }
}
/* A nullable jsonb column opts in independently on either heap. */
static int gextra_column(Oid heap)
{
    int att=get_attnum(heap,"pgadj_props");
    if(att<=0 || get_atttype(heap,att)!=JSONBOID) return 0;
    return att;
}
/* Resolve each catalog column once per relation scan. Values are borrowed
 * from the active slot only. Copy the label IDs and decoded names before
 * advancing, so no catalog tuple or mapping survives its query snapshot. */
static inline Datum
gm_value(Relation r,TupleTableSlot *slot,AttrNumber *att,const char *name,Oid type)
{
    bool null;
    Datum value;
    if(!*att){
        *att=field(r,name);
        require(TupleDescAttr(RelationGetDescr(r),*att-1)->atttypid==type,
                "pgadj: invalid catalog attribute %s",name);
    }
    value=slot_getattr(slot,*att,&null);
    require(!null,"pgadj: invalid catalog attribute %s",name);
    return value;
}

#include "gx_mapping.inc"
static void gmodel(GQuery *q,Datum graph)
{
    ExpandSpec spec={0};
    MemoryContext owner=CurrentMemoryContext,decoded=NULL;
    StringInfoData image={0};
    uint64 epoch=0;
    for(int k=0;k<3;k++){
        Relation r=catalog_open(k==0?"registry":k==1?"vertex_model":"edge_model");
        TupleTableSlot *slot=table_slot_create(r,NULL);
        struct {
            AttrNumber v,e,generation,label,label_ids,properties,columns_,filter_column;
            AttrNumber key_name,list_fields,filter_value,column_name,logical_type;
            AttrNumber type_id,source_label,target_label,property_name;
        } attrs={0};
        ScanKeyData sk;
        TableScanDesc scan;
        text_key(&sk,r,k?"graph_name":"name",graph);
        scan=table_beginscan(r,GetActiveSnapshot(),1,&sk);
        while(table_scan_getnextslot(scan,ForwardScanDirection,slot)){
#define FIELD(n,t) gm_value(r,slot,&attrs.n,#n,t)
#define GTEXT(n) TextDatumGetCString(FIELD(n,TEXTOID))
            if(k==0){
                spec.heap=DatumGetObjectId(FIELD(v,OIDOID));
                spec.edges=DatumGetObjectId(FIELD(e,OIDOID));
                spec.generation=DatumGetInt64(FIELD(generation,INT8OID));
                q->db=gx_open(&spec,q->info);
                q->graph=spec;
                q->vertex_props=gextra_column(spec.heap);
                q->edge_props=gextra_column(spec.edges);
            }else if(k==1){
                ArrayType *a=DatumGetArrayTypePCopy(FIELD(label_ids,INT4ARRAYOID));
                int n,m,nlists=0;
                char **keys=names(DatumGetArrayTypeP(FIELD(properties,TEXTARRAYOID)),&n);
                char **cols=names(DatumGetArrayTypeP(FIELD(columns_,TEXTARRAYOID)),&m);
                char *filter=GTEXT(filter_column),*key=GTEXT(key_name);
                ArrayType *lists=DatumGetArrayTypeP(FIELD(list_fields,TEXTARRAYOID));
                char **split=ARR_NDIM(lists)?names(lists,&nlists):NULL;
                GLabel *l;
                gxneed(n==m && q->nlabels<GX_SLOTS && ARR_NDIM(a)==1 && !ARR_HASNULL(a),"invalid model");
                l=&q->labels[q->nlabels++];
                l->name=GTEXT(label);
                l->ids=(int *)ARR_DATA_PTR(a);
                l->n=ARR_DIMS(a)[0];
                if(*filter){
                    l->filteratt=get_attnum(spec.heap,filter);
                    l->filter=GTEXT(filter_value);
                    gxneed(l->filteratt>0 && get_atttype(spec.heap,l->filteratt)==TEXTOID,"invalid discriminator");
                }
                for(int i=0;i<n;i++){
                    int att=get_attnum(spec.heap,cols[i]);
                    GField *f=gfield(q,keys[i]);
                    gxneed(att>0,"unknown vertex column %s",cols[i]);
                    if(!f){
                        gxneed(q->nfields<GX_SLOTS,"too many fields");
                        f=&q->fields[q->nfields++];
                        f->name=keys[i]; f->att=att; f->type=get_atttype(spec.heap,att);
                        gxneed(f->type==INT8OID || f->type==INT4OID || f->type==TEXTOID || f->type==BOOLOID ||
                               f->type==FLOAT8OID,
                               "unsupported property type");
                    }
                    gxneed(f->att==att,"conflicting vertex mappings for %s",keys[i]);
                    for(int j=0;j<nlists;j++) if(gxstr(split[j],keys[i])) f->split=true;
                    l->columns=bms_add_member(l->columns,att);
                    if(gxstr(key,keys[i])) l->key=att;
                }
            }else{
                GType *t;
                char *attr=GTEXT(column_name);
                gxneed(q->ntypes<GX_SLOTS,"too many types");
                t=&q->types[q->ntypes++];
                t->name=GTEXT(logical_type);
                if(!*t->name) t->name=GTEXT(label);
                t->kind=DatumGetInt32(FIELD(type_id,INT4OID));
                t->src=GTEXT(source_label);t->dst=GTEXT(target_label);
                t->field=GTEXT(property_name);
                if(*attr){
                    t->att=get_attnum(spec.edges,attr);
                    gxneed(t->att>0 && get_atttype(spec.edges,t->att)==INT8OID,"invalid edge property");
                }
            }
#undef GTEXT
#undef FIELD
        }
        ExecDropSingleTupleTableSlot(slot);
        table_endscan(scan);
        table_close(r,NoLock);
        gxneed(q->db,"unknown graph");
        if(!k && q->line && !q->writing && pgadj_plan_cache){
            bool reusable;
            epoch=gp_epoch;
            decoded=AllocSetContextCreate(owner,"pgadj model declarations",ALLOCSET_SMALL_SIZES);
            MemoryContextSwitchTo(decoded);
            initStringInfo(&image);
            reusable=gm_image(graph,&image);
            MemoryContextSwitchTo(owner);
            if(reusable && gm_reuse(q,&image)){
                MemoryContextDelete(decoded);
                return;
            }
            if(reusable) MemoryContextSwitchTo(decoded);
            else{
                MemoryContextDelete(decoded);
                decoded=NULL;
            }
        }
    }
    if(decoded){
        MemoryContextSwitchTo(owner);
        gm_publish(q,decoded,&image,epoch);
    }
}
