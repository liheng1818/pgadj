/* Frontier decisions use the same units (adjacency visits) for all
 * alternatives. Separate legality, ranking and guarded execution. */
typedef struct GOption {
    bool edge;
    GRange *scan;
    double rows,population,cost,work;
} GOption;

static void
gf_note(GQuery *q,const char *fmt,...)
{
    StringInfo b=&q->choices;
    if(b->len>16384) return;
    for(;;){
        va_list ap;
        int need;
        va_start(ap,fmt);
        need=appendStringInfoVA(b,fmt,ap);
        va_end(ap);
        if(!need) break;
        enlargeStringInfo(b,need);
    }
}

static bool
gf_range_option(GFront *f,GOption *o,bool edge)
{
    GQuery *q=f->q;
    GStage *s=f->walk.out->stage;
    GMatch *m=f->walk.match;
    GVertex *v=m->p->v+1;
    GRel *r=m->p->r;
    int strategy;
    int64 value=0;
    const char *name=edge?"edge":"ordered";
    if(m->n!=1 || !f->estimate) return false;
    o->edge=edge;
    if(edge){
        GType *t=r->types[0];
        if(r->n!=1 || r->slot<0 || r->dir==2 || !t->att) return false;
        strategy=gf_bound(m->where,r->slot,t->field,&value);
        if(!strategy) return false;
        o->scan=gx_range_open(q->db,true,t->att,strategy,value,&t->kind,1,false);
    }else{
        GExpr *x=s->leading;
        GField *field;
        if(!x || x->op!=X_PROP || x->a[0]->op!=X_VAR || x->a[0]->slot!=v->slot ||
           !v->label || s->limit>4096 || f->estimate<s->limit) return false;
        field=gfield(q,x->name);
        strategy=gf_bound(m->where,v->slot,x->name,&value);
        if(!strategy || !field || field->type!=INT8OID) return false;
        o->scan=gx_range_open(q->db,false,field->att,strategy,value,
                              v->label->ids,v->label->n,s->dir[0]<0);
    }
    if(!o->scan){
        gf_note(q," %s=no-covering-index",name);
        return false;
    }
    o->rows=gx_range_estimate(o->scan,strategy,value,&o->population);
    /* Estimate the ordered prefix needed to fill K. A property probe
     * entails a heap fetch. A buffered edge also consumes work_mem. */
    o->work=edge?o->rows:Min(o->rows,s->limit*Max(1.,o->population/f->estimate));
    o->cost=4+o->work*(edge?1.25:2.25);
    if(edge && o->work*sizeof(GEdge)>work_mem*512.)
        o->cost+=o->work*0.5;
    q->info->alternatives++;
    gf_note(q," %s(pop=%.0f range=%.1f visits=%.1f cost=%.1f)",name,
            o->population,o->rows,o->work,o->cost);
    return true;
}
