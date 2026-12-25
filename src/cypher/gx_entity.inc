/* Graph values stay lightweight in the pipeline. Only a requested projection
 * materializes labels and properties under the query's active snapshot. */
static GV gprop(GQuery *,GV,char *);

static GType *
ge_type(GQuery *q,GEdge *edge)
{
    for(int i=0;i<q->ntypes;i++)
        if(q->types[i].kind==edge->kind) return q->types+i;
    invalid("pgadj: unmapped relationship type");
    return NULL;
}

static bool
ge_label(GQuery *q,int64 vid,int label,GLabel *l)
{
    for(int j=0;j<l->n;j++){
        if(label==l->ids[j]){
            bool z;
            Datum d;
            if(!l->filteratt) return true;
            d=gx_attr(q->db,vid,l->filteratt,TEXTOID,&z);
            return !z && gxstr(TextDatumGetCString(d),l->filter);
        }
    }
    return false;
}

static GV
ge_labels(GQuery *q,GV v)
{
    GV names=glist(GLIST,4);
    int label;
    gxneed(v.tag==GNODE,"labels() requires a vertex");
    label=gx_label(q->db,v.i);
    for(int j=0;j<q->nlabels;j++)
        if(ge_label(q,v.i,label,q->labels+j))
            gappend(names.l,gtext(q->labels[j].name));
    return names;
}

/* Keep map keys in the same order as the binder and JSONB parameter adapter. */
static void
ge_put(GList *m,char *key,GV val)
{
    int i=m->n;
    if(!val.tag) return;
    gxneed(i<m->cap,"property map overflow");
    while(i && strcmp(m->names[i-1],key)>0){
        m->names[i]=m->names[i-1];
        m->v[i]=m->v[i-1];
        i--;
    }
    gxneed(!i || !gxstr(m->names[i-1],key),"duplicate property %s",key);
    m->names[i]=key;
    m->v[i]=val;
    m->n++;
}

static GV
ge_properties(GQuery *q,GV v)
{
    GV map;
    if(v.tag==GMAP) return v;
    gxneed(v.tag==GNODE || v.tag==GREL,"expected graph entity");
    map=glist(GMAP,v.tag==GNODE?q->nfields:1);
    map.l->names=gxnew(char *,map.l->cap);
    if(v.tag==GREL){
        GType *t=ge_type(q,v.e);
        if(t->att) ge_put(map.l,t->field,gprop(q,v,t->field));
    }else{
        int label=gx_label(q->db,v.i);
        Bitmapset *atts=NULL;
        for(int j=0;j<q->nlabels;j++){
            GLabel *l=q->labels+j;
            if(ge_label(q,v.i,label,l)) atts=bms_add_members(atts,l->columns);
        }
        for(int i=0;i<q->nfields;i++){
            GField *f=q->fields+i;
            if(bms_is_member(f->att,atts)) ge_put(map.l,f->name,gprop(q,v,f->name));
        }
        bms_free(atts);
    }
    return map;
}
