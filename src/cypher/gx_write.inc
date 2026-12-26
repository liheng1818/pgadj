/* Volatile Cypher plans. Bind the entire statement first. Each mutation
 * consumes a materialized input, and opens a fresh reader after publication. */
#include "executor/spi.h"
#include "commands/sequence.h"
#include "utils/json.h"
#include "utils/numeric.h"
#include "utils/snapmgr.h"
#include "access/htup_details.h"
#include "utils/array.h"
typedef struct WEntity {
    int slot,left,right,dir;
    GLabel *label;
    GType *type;
    GExpr *props;
    GExpr *initial_set; /* a bound scalar folded after endpoint revalidation */
} WEntity;
typedef struct WSet {
    int slot;
    char *key;
    GExpr *val;
    GExpr *patch;
    GV *prepared;
} WSet;
typedef struct WStep {
    GStage *read,*pass;
    List *creates,*updates,*oncreate,*deletes;
    bool merge,detach,returns;
} WStep;
typedef struct WNewLabel {
    int64 id;
    GLabel *label;
} WNewLabel;
typedef struct WPlan {
    GQuery *q;
    GDml binding;
    Datum graph;
    int64 count[5],vid,eid;
    bool allocated;  /* only for old graphs without sequences */
    Oid vseq,eseq;
    HTAB *newlabels;
    Relation v,e;
} WPlan;

static GStage *wpass(GQuery *q)
{
    GStage *s=gxnew(GStage,1);
    gxneed(q->ns<=GX_MAX,"too many live columns");
    s->n=s->nout=q->ns;s->limit=-1;
    s->cols=gxnew(GColumn,Max(1,s->n));
    for(int j=0;j<s->n;j++){
        GColumn *c=s->cols+j;
        c->name=q->scope[j].name;
        c->slot=q->scope[j].slot;
        c->expr=gexpr(X_VAR,0);c->expr->slot=c->slot;
    }
    return s;
}

static bool wcontains(GLabel *l,int k)
{
    for(int i=0;i<l->n;i++) if(l->ids[i]==k) return true;
    return false;
}

static void wcreate(GQuery *q,WStep *w,cypher_path *path,GPath *merge)
{
    int n=list_length(path->path)/2;
    int *slots=gxnew(int,n+1);
    gxneed(!path->selector && !path->var_name && (!merge || n<=1),"invalid CREATE or MERGE path");
    for(int i=0;i<=n;i++){
        cypher_node *a=list_nth(path->path,2*i);
        int slot=merge?merge->v[i].slot:gslot(q,a->name);
        WEntity *v;
        if((merge && !merge->v[i].fresh) || (!merge && slot>=0)){
            gxneed(!a->props && !a->label,"bound endpoint must be a bare variable");
            slots[i]=slot;
            continue;
        }
        gxneed(a->label && !a->use_equals,"CREATE requires a mapped vertex label");
        v=gxnew(WEntity,1);
        v->label=glabel(q,a->label);
        gxneed(v->label->n==1,"cannot instantiate a union label");
        if(a->second_label)
            gxneed(wcontains(glabel(q,a->second_label),v->label->ids[0]),"incompatible secondary label");
        if(a->props){
            v->props=gbind(q,a->props);
            gxneed(v->props->op==X_MAP,"expected a property map");
            for(int j=0;j<v->props->n;j++){
                GField *f=gfield(q,v->props->keys[j]);
                gxneed(f?bms_is_member(f->att,v->label->columns):q->vertex_props!=0,"unknown property %s",v->props->keys[j]);
            }
        }
        slots[i]=v->slot=merge?slot:gdeclare(q,a->name);
        w->creates=lappend(w->creates,v);
        gop(q,"GraphCreateVertex");
    }
    for(int i=0;i<n;i++){
        cypher_relationship *a=list_nth(path->path,2*i+1);
        WEntity *e=gxnew(WEntity,1);
        gxneed(a->dir && list_length(a->types)==1 && !a->varlen && !a->use_equals,"CREATE requires one directed type");
        for(int j=0;j<q->ntypes;j++)
            if(gxstr(q->types[j].name,strVal(linitial(a->types)))){
                gxneed(!e->type || (e->type->att==q->types[j].att &&
                       (!e->type->att || gxstr(e->type->field,q->types[j].field))),
                       "incompatible relationship properties");
                e->type=q->types+j;
            }
        gxneed(e->type,"unknown CREATE relationship");
        e->left=slots[i+(a->dir<0)];e->right=slots[i+(a->dir>0)];
        if(a->props){
            e->props=gbind(q,a->props);
            gxneed(e->props->op==X_MAP,"expected a relationship property map");
            for(int j=0;j<e->props->n;j++)
                gxneed(q->edge_props || (e->type->att && gxstr(e->props->keys[j],e->type->field)),
                       "unknown relationship property %s",e->props->keys[j]);
        }
        gxneed(merge || gslot(q,a->name)<0,"duplicate relationship variable");
        e->slot=merge?merge->r[i].slot:gdeclare(q,a->name);
        w->creates=lappend(w->creates,e);
        gop(q,"GraphCreateEdge");
    }
}

static List *wset_bind(GQuery *q,List *items,bool remove)
{
    List *result=NIL;
    ListCell *cell;
    foreach(cell,items){
        cypher_set_item *a=lfirst(cell);
        GExpr *p=gbind(q,a->prop);
        WSet *u=gxnew(WSet,1);
        if(a->is_add && !remove && p->op==X_VAR){
            GExpr *map=gbind(q,a->expr);
            bool literal=map->op==X_MAP;
            int n;
            gxneed(literal || (map->op==X_CONST && map->constant.tag==GMAP),
                   "SET += expects a literal or parameter map");
            n=literal?map->n:map->constant.l->n;
            for(int i=0;i<n;i++){
                WSet *item=gxnew(WSet,1);
                item->slot=p->slot;
                item->patch=map;
                item->key=literal?map->keys[i]:map->constant.l->names[i];
                if(literal) item->val=map->a[i];
                else{
                    item->val=gexpr(X_CONST,0);
                    item->val->constant=map->constant.l->v[i];
                }
                result=lappend(result,item);
            }
            gop(q,"GraphPatchProperties");
            continue;
        }
        gxneed(!a->is_add && p->op==X_PROP && p->a[0]->op==X_VAR,"expected entity.property");
        u->slot=p->a[0]->slot;u->key=p->name;
        if(!remove) u->val=gbind(q,a->expr);
        result=lappend(result,u);
        gop(q,remove?"GraphRemoveProperty":"GraphSetProperty");
    }
    return result;
}

static List *wbind(GQuery *q,List *clauses)
{
    List *steps=NIL;
    int at=0;
    bool writes=false;
    gxneed(list_length(clauses)>=2 && list_length(clauses)<=GX_MAX && !llast(clauses),"invalid write statement");
    while(at<list_length(clauses)-1){
        Node *n=list_nth(clauses,at);
        WStep *w=gxnew(WStep,1);
        GMatch *m=NULL;
        char **hidden=NULL;
        ListCell *cell;
        if(is_ag_node(n,cypher_with) || is_ag_node(n,cypher_return)){
            w->returns=is_ag_node(n,cypher_return);
            w->read=gbstage(q,clauses,&at);
        }else{
            at++;
            if(is_ag_node(n,cypher_match)){
                cypher_match *a=(cypher_match *)n;
                m=gbmatch(q,a->pattern,a->where,a->optional);
            }else if(is_ag_node(n,cypher_unwind)){
                ResTarget *t=((cypher_unwind *)n)->target;
                m=gxnew(GMatch,1);
                m->unwind=gbind(q,t->val);m->lo=gdeclare(q,t->name);
                gop(q,"Unwind");
            }else{
                writes=true;
                gop(q,"GraphEager");
                if(is_ag_node(n,cypher_create)){
                    foreach(cell,((cypher_create *)n)->pattern)
                        wcreate(q,w,lfirst(cell),NULL);
                }else if(is_ag_node(n,cypher_set)){
                    cypher_set *a=(cypher_set *)n;
                    w->updates=wset_bind(q,a->items,a->is_remove);
                }else if(is_ag_node(n,cypher_delete)){
                    cypher_delete *a=(cypher_delete *)n;
                    w->detach=a->detach;
                    foreach(cell,a->exprs) w->deletes=lappend(w->deletes,gbind(q,lfirst(cell)));
                    gop(q,a->detach?"GraphDetachDelete":"GraphDelete");
                }else if(is_ag_node(n,cypher_merge)){
                    cypher_merge *a=(cypher_merge *)n;
                    cypher_path *p=(cypher_path *)a->path;
                    w->merge=true;
                    gop(q,"GraphMerge");
                    gxneed(is_ag_node(p,cypher_path),"invalid MERGE");
                    /* Anonymous targets still require a match-presence
                     * slot. Drop the synthetic symbol after this stage. */
                    if(list_length(p->path)==3){
                        cypher_relationship *rel=list_nth(p->path,1);
                        if(!rel->name) hidden=&rel->name;
                    }else if(list_length(p->path)==1){
                        cypher_node *v=linitial(p->path);
                        if(!v->name) hidden=&v->name;
                    }
                    if(hidden){
                        *hidden=psprintf("__pgadj_merge_%d",at);
                        while(gslot(q,*hidden)>=0) *hidden=psprintf("_%s",*hidden);
                    }
                    m=gbmatch(q,list_make1(p),NULL,true);
                    gxneed(!m->p->reverse && (!m->p->n || (!m->p->v[0].fresh && !m->p->v[1].fresh)),
                           "MERGE edges require bound endpoints");
                    wcreate(q,w,p,m->p);
                    gxneed(list_length(w->creates)==1 && ((WEntity *)linitial(w->creates))->slot>=0,
                           "MERGE requires a single target");
                    w->updates=wset_bind(q,a->on_match,false);
                    w->oncreate=wset_bind(q,a->on_create,false);
                }else invalid("pgadj: unsupported write clause");
                w->pass=wpass(q);
            }
            if(m){
                w->read=wpass(q);
                w->read->m=gxnew(GMatch *,1);w->read->m[0]=m;w->read->nm=1;
                for(int j=0;j<m->n;j++) for(int h=0;h<m->p[j].n;h++) m->p[j].r[h].payload=true;
            }
        }
        if(hidden){
            gxneed(q->ns>0 && gxstr(q->scope[q->ns-1].name,*hidden),"invalid MERGE scope");
            q->ns--;
            *hidden=NULL;
        }
        steps=lappend(steps,w);
    }
    gxneed(writes,"expected a write clause");
    return steps;
}

static char *wtext(GV v,bool split)
{
    if(!v.tag) return NULL;
    if(split){
        StringInfoData buf;
        gxneed(v.tag==GLIST,"expected a text list");
        initStringInfo(&buf);
        for(int i=0;i<v.l->n;i++){
            GV val=v.l->v[i];
            gxneed(val.tag==GSTR && *val.s && !strchr(val.s,';'),"unrepresentable list element");
            if(i) appendStringInfoChar(&buf,';');
            appendStringInfoString(&buf,val.s);
        }
        return buf.data;
    }
    if(v.tag==GSTR) return v.s;
    if(v.tag==GREAL) return DatumGetCString(DirectFunctionCall1(float8out,Float8GetDatum(v.d)));
    if(v.tag==GBOOL) return v.i?"true":"false";
    gxneed(v.tag==GINT,"expected a mapped scalar");
    return psprintf(INT64_FORMAT,v.i);
}

static void wput(TupleDesc d,Datum *values,bool *nulls,int att,GV value,bool split)
{
    Oid type;
    gxneed(att>0 && att<=d->natts,"unbound column");
    if(!value.tag) return;
    type=TupleDescAttr(d,att-1)->atttypid;
    if(type==TEXTOID){
        gxneed(split || value.tag==GSTR,"expected text");
        values[att-1]=CStringGetTextDatum(wtext(value,split));
    }else if(type==FLOAT8OID && gnum(value)) values[att-1]=Float8GetDatum(gdbl(value));
    else if(type==BOOLOID && value.tag==GBOOL) values[att-1]=BoolGetDatum(value.i);
    else if(type==INT8OID && value.tag==GINT) values[att-1]=Int64GetDatum(value.i);
    else if(type==INT4OID && value.tag==GINT && value.i>=PG_INT32_MIN && value.i<=PG_INT32_MAX)
        values[att-1]=Int32GetDatum(value.i);
    else invalid("pgadj: property type mismatch");
    nulls[att-1]=false;
}

static void wrefresh(WPlan *p)
{
    GQuery *q=p->q;
    gx_close(q->db);
    CommandCounterIncrement();
    UpdateActiveSnapshotCommandId();
    q->db=gx_open(&q->graph,q->info);
}

static char *wtable(Relation r)
{
    return quote_qualified_identifier(get_namespace_name(RelationGetNamespace(r)),RelationGetRelationName(r));
}

static void wlegacy_allocate(WPlan *p)
{
    bool z;
    char *sql;
    if(p->allocated) return;
    sql=psprintf("SELECT greatest(coalesce(max(vid),0),coalesce((SELECT vid FROM pgadj.write_ids WHERE generation=" INT64_FORMAT "),0)),"
                 "greatest(coalesce((SELECT max(eid) FROM %s),0),coalesce((SELECT eid FROM pgadj.write_ids WHERE generation=" INT64_FORMAT "),0)) FROM %s",
                 p->q->graph.generation,wtable(p->e),p->q->graph.generation,wtable(p->v));
    if(SPI_execute(sql,true,1)!=SPI_OK_SELECT || SPI_processed!=1) invalid("pgadj: id high water mark");
    p->vid=DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,1,&z));
    p->eid=DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,2,&z));
    p->allocated=true;
}

/* Old graphs run only under the exclusive gate when creating entities.
 * Never mix legacy high-water marks with a partial sequence pair. */
static void wsequences(WPlan *p)
{
    Oid schema=get_namespace_oid("pgadj",false);
    int64 gen=p->q->graph.generation;
    p->vseq=get_relname_relid(psprintf("vid_" INT64_FORMAT,gen),schema);
    p->eseq=get_relname_relid(psprintf("eid_" INT64_FORMAT,gen),schema);
    gxneed(OidIsValid(p->vseq)==OidIsValid(p->eseq),"incomplete graph ID sequences");
}

static int64 wnext(WPlan *p,bool edge)
{
    Oid seq=edge?p->eseq:p->vseq;
    int64 *id=edge?&p->eid:&p->vid;
    if(OidIsValid(seq)) return nextval_internal(seq,true);
    wlegacy_allocate(p);
    gxneed(*id<PG_INT64_MAX,"graph ID overflow");
    return ++*id;
}

static int wmatch_label(WPlan *p,const char *name,int64 id)
{
    GLabel *l;
    WNewLabel *entry;
    if(!*name || gxstr(name,"Entity")) return 0;
    l=glabel(p->q,name);
    entry=p->newlabels?hash_search(p->newlabels,&id,HASH_FIND,NULL):NULL;
    if(entry){
        GLabel *actual=entry->label;
        if(!wcontains(l,actual->ids[0]) || (l->filteratt && l!=actual)) return -1;
    }else{
        /* A type check must not bind the endpoint into the caller's slot 0. */
        if(!ge_label(p->q,id,gx_label(p->q->db,id),l)) return -1;
    }
    return l->filteratt?3:l->n==1?2:1;
}

static GType *wresolve(WPlan *p,const char *name,int64 a,int64 b)
{
    GType *winner=NULL;
    int best=-1;
    for(int i=0;i<p->q->ntypes;i++){
        GType *t=p->q->types+i;
        int x,y;
        if(!gxstr(t->name,name)) continue;
        x=wmatch_label(p,t->src,a);y=wmatch_label(p,t->dst,b);
        if(x<0 || y<0 || x+y<best) continue;
        winner=x+y==best?NULL:t;
        best=x+y;
    }
    gxneed(winner,"missing or ambiguous mapping for %s",name);
    return winner;
}

static int64 wnew(WPlan *p,WEntity *x,Datum *row)
{
    GQuery *q=p->q;
    Relation r=x->type?p->e:p->v;
    TupleDesc d=RelationGetDescr(r);
    Datum *values=gxnew(Datum,d->natts);
    bool *nulls=gxnew(bool,d->natts);
    HeapTuple tuple;
    int64 id;
    GV extra=gnull();
    if(x->props && (x->type?q->edge_props:q->vertex_props)){
        extra=glist(GMAP,x->props->n);
        extra.l->names=gxnew(char *,extra.l->cap);
    }
    memset(nulls,true,d->natts);
#define ADDCOL(k,v) wput(d,values,nulls,get_attnum(RelationGetRelid(r),k),gint(v),false)
    if(x->type){
        GV a=q->env[x->left],b=q->env[x->right];
        GEdge *e=gxnew(GEdge,1);
        GType *t;
        gxneed(a.tag==GNODE && b.tag==GNODE,"expected two vertices");
        t=wresolve(p,x->type->name,a.i,b.i);
        id=wnext(p,true);
        ADDCOL("src",a.i);ADDCOL("dst",b.i);ADDCOL("eid",id);ADDCOL("type_id",t->kind);
        *e=(GEdge){.id=id,.src=a.i,.dst=b.i,.kind=t->kind,.loaded=true,.null=true};
        if(x->initial_set){
            GV value=x->initial_set->constant;
            wput(d,values,nulls,t->att,value,false);
            e->null=false;
            e->value=value.i;
            p->count[4]++; /* preserve cypher_write's logical SET count */
        }
        if(x->props) for(int j=0;j<x->props->n;j++){
            GV val=geval(q,x->props->a[j]);
            char *key=x->props->keys[j];
            if(t->att && gxstr(key,t->field)){
                wput(d,values,nulls,t->att,val,false);
                e->null=!val.tag;e->value=val.i;
            }else ge_put(extra.l,key,val);
        }
        if(x->slot>=0) q->env[x->slot]=(GV){.tag=GREL,.e=e};
    }else{
        WNewLabel *entry;
        id=wnext(p,false);
        if(!p->newlabels){
            HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(WNewLabel),.hcxt=q->root};
            p->newlabels=hash_create("pgadj new vertex labels",16,&ctl,HASH_BLOBS|HASH_ELEM|HASH_CONTEXT);
        }
        entry=hash_search(p->newlabels,&id,HASH_ENTER,NULL);
        entry->label=x->label;
        ADDCOL("vid",id);ADDCOL("label_id",x->label->ids[0]);
        if(x->label->filteratt) wput(d,values,nulls,x->label->filteratt,gtext(x->label->filter),false);
        if(x->props) for(int j=0;j<x->props->n;j++){
            GField *f=gfield(q,x->props->keys[j]);
            GV val=geval(q,x->props->a[j]);
            if(f) wput(d,values,nulls,f->att,val,f->split);
            else ge_put(extra.l,x->props->keys[j],val);
        }
        q->env[x->slot]=gnode(id);
    }
#undef ADDCOL
    if(extra.tag){
        int att=x->type?q->edge_props:q->vertex_props;
        values[att-1]=gx_jsonb(extra);
        nulls[att-1]=false;
    }
    tuple=heap_form_tuple(d,values,nulls);
    *row=HeapTupleGetDatum(tuple);
    return id;
}

static int64 wdml(WPlan *p,const char *op,Datum *ids,int n,const char *column,text *val,Relation insert)
{
    ArrayType *keys=NULL,*rows=NULL;
    if(!n) return 0;
    if(insert) rows=construct_array(ids,n,insert->rd_rel->reltype,-1,false,TYPALIGN_DOUBLE);
    else keys=construct_array(ids,n,INT8OID,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE);
    p->q->info->write_batches++;
    return pgadj_dml(&p->binding,p->graph,op,keys,column,val,rows);
}

static int widcmp(const void *a,const void *b)
{
    int64 x=DatumGetInt64(*(const Datum *)a),y=DatumGetInt64(*(const Datum *)b);
    return x<y?-1:x>y;
}

/* Preserve the logical rows for RETURN and WITH. Only deduplicate the
 * physical write set. This includes parallel edges and loops by EID. */
static int wunique(Datum *keys,int n)
{
    int used=0;
    if(n>1) qsort(keys,n,sizeof(Datum),widcmp);
    for(int j=0;j<n;j++)
        if(!used || DatumGetInt64(keys[used-1])!=DatumGetInt64(keys[j]))
            keys[used++]=keys[j];
    return used;
}

static uint64 welapsed(instr_time start)
{
    instr_time now;
    INSTR_TIME_SET_CURRENT(now);
    INSTR_TIME_SUBTRACT(now,start);
    return INSTR_TIME_GET_MICROSEC(now);
}

static void wdelete(WPlan *p,WStep *w,GOutput *in)
{
    GQuery *q=p->q;
    ArrayBuildState *vids=NULL,*eids=NULL;
    ListCell *cell;
    instr_time start;
    INSTR_TIME_SET_CURRENT(start);
    for(int i=0;i<in->n;i++){
        gassign(q,in->stage,in->rows[i]->v);
        foreach(cell,w->deletes){
            GV v=geval(q,lfirst(cell));
            if(!v.tag) continue;
            if(v.tag==GNODE){
                vids=accumArrayResult(vids,Int64GetDatum(v.i),false,INT8OID,q->root);
                q->info->delete_inputs++;
            }else if(v.tag==GREL)
                eids=accumArrayResult(eids,Int64GetDatum(v.e->id),false,INT8OID,q->root);
            else invalid("pgadj: DELETE requires a graph entity");
        }
    }
    if(vids){
        vids->nelems=wunique(vids->dvalues,vids->nelems);
        if(w->detach) for(int i=0;i<vids->nelems;i++){
            GEdge edge;
            GArcCursor *c=gx_cursor_open(q->db,DatumGetInt64(vids->dvalues[i]),0,2,0,0);
            q->info->detach_visits++;
            while(gx_cursor_next(c,&edge))
                eids=accumArrayResult(eids,Int64GetDatum(edge.id),false,INT8OID,q->root);
            gx_cursor_close(c);
        }
    }
    if(eids){
        eids->nelems=wunique(eids->dvalues,eids->nelems);
        q->info->delete_edge_keys+=eids->nelems;
    }
    q->info->detach_us+=welapsed(start);
    if(eids){
        p->count[3]+=wdml(p,"edelete",eids->dvalues,eids->nelems,NULL,NULL,NULL);
    }
    if(vids) p->count[2]+=wdml(p,"vdelete",vids->dvalues,vids->nelems,NULL,NULL,NULL);
    wrefresh(p);
}

/* Only called after target locking and the new statement snapshot. Preserve
 * unrelated keys. Null removes a key, including for SET += and REMOVE. */
static char *wpatch(GQuery *q,GV v,char *key,GV value)
{
    GV old=ge_extra(q,v);
    GV map=glist(GMAP,old.tag?old.l->n+1:1);
    StringInfoData buf;
    map.l->names=gxnew(char *,map.l->cap);
    if(old.tag) for(int j=0;j<old.l->n;j++){
        if(!gxstr(old.l->names[j],key))
            ge_put(map.l,old.l->names[j],old.l->v[j]);
    }
    ge_put(map.l,key,value);
    initStringInfo(&buf);
    gx_json(&buf,map);
    return buf.data;
}

/* Bind one typed assignment per physical key. UPDATE FROM must never
 * see two values for a single target. Preserve the original ordered runs
 * when a key is repeated, including NULL transitions and RETURN rows. */
static bool wsame(const char *a,const char *b)
{
    return a && b?gxstr(a,b):a==b;
}

static void wassign(WPlan *p,bool vertex,Datum *ids,int n,char *col,char **values)
{
    const char *op=vertex?"vset":"eset";
    int first=1;
    while(first<n && wsame(values[0],values[first])) first++;
    if(first<n){
        Datum *keys=palloc_array(Datum,n);
        memcpy(keys,ids,n*sizeof(Datum));
        if(wunique(keys,n)==n){
            bool *nulls=gxnew(bool,n);
            int lb=1;
            for(int i=0;i<n;i++){
                nulls[i]=!values[i];
                keys[i]=nulls[i]?0:CStringGetTextDatum(values[i]);
            }
            p->binding.assignments=construct_md_array(keys,nulls,1,&n,&lb,TEXTOID,-1,false,TYPALIGN_INT);
            p->count[4]+=wdml(p,op,ids,n,col,NULL,NULL);
            p->binding.assignments=NULL;
            p->q->info->vector_rows+=n;
            return;
        }
    }
    for(int i=0;i<n;){
        int end=i+1;
        while(end<n && wsame(values[i],values[end])) end++;
        p->count[4]+=wdml(p,op,ids+i,end-i,col,values[i]?cstring_to_text(values[i]):NULL,NULL);
        i=end;
    }
}

static void wupdates(WPlan *p,List *sets,GOutput *o)
{
    GQuery *q=p->q;
    GExpr *prepared=NULL;
    ListCell *lc;
    foreach(lc,sets){
        WSet *u=lfirst(lc);
        Datum *ids=gxnew(Datum,o->n+1);
        int n=0;
        bool vertex=false;
        char *col=NULL,**values=gxnew(char *,o->n+1);
        int prevatt=0;
        if(u->patch && u->patch!=prepared){
            ListCell *entry;
            prepared=u->patch;
            foreach(entry,sets){
                WSet *v=lfirst(entry);
                if(v->patch!=prepared) continue;
                v->prepared=gxnew(GV,o->n+1);
                for(int i=0;i<o->n;i++){
                    gassign(q,o->stage,o->rows[i]->v);
                    if(q->env[v->slot].tag) v->prepared[i]=gcopy(geval(q,v->val));
                }
            }
        }
        for(int i=0;i<o->n;i++){
            GV v,val;
            int att=0;
            bool split=false,extra=false;
            char *s,*field;
            gassign(q,o->stage,o->rows[i]->v);
            v=q->env[u->slot];
            if(!v.tag) continue;
            val=u->patch?u->prepared[i]:u->val?geval(q,u->val):gnull();
            if(v.tag==GNODE){
                GField *f=gfield(q,u->key);
                int k=gx_label(q->db,v.i);
                if(f) for(int j=0;j<q->nlabels;j++){
                    GLabel *l=q->labels+j;
                    if(wcontains(l,k) && bms_is_member(f->att,l->columns)) att=f->att;
                }
                if(!f && q->vertex_props){extra=true;att=q->vertex_props;}
                gxneed(att,"unknown vertex property %s",u->key);
                split=f && f->split;
            }else if(v.tag==GREL){
                for(int j=0;j<q->ntypes;j++){
                    GType *t=q->types+j;
                    if(t->kind==v.e->kind && gxstr(t->field,u->key)) att=t->att;
                }
                if(!att && q->edge_props){extra=true;att=q->edge_props;}
                else{
                    gxneed(att && (!val.tag || val.tag==GINT),"invalid edge property %s",u->key);
                    v.e->value=val.i;v.e->null=!val.tag;v.e->loaded=true;
                }
            }else invalid("pgadj: SET needs a graph entity");
            field=att==prevatt && vertex==(v.tag==GNODE)?col:
                  get_attname(v.tag==GNODE?q->graph.heap:q->graph.edges,att,false);
            s=extra?wpatch(q,v,u->key,val):wtext(val,split);
            if(n && (vertex!=(v.tag==GNODE) || att!=prevatt)){
                wassign(p,vertex,ids,n,col,values);
                n=0;
            }
            vertex=v.tag==GNODE;
            ids[n++]=Int64GetDatum(vertex?v.i:v.e->id);
            values[n-1]=s;col=field;prevatt=att;
        }
        if(n){
            wassign(p,vertex,ids,n,col,values);
            wrefresh(p);
        }
    }
}

static GOutput *wapply(WPlan *p,WStep *w,GOutput *input)
{
    GQuery *q=p->q;
    int nr=input?input->n:1;
    ListCell *lc;
    bool found=false;
    GOutput *o=gxnew(GOutput,1);
    MemoryContext old;
    if(w->merge && nr){
        WEntity *x=linitial(w->creates);
        gassign(q,input->stage,input->rows[0]->v);
        found=q->env[x->slot].tag!=GNUL;
    }
    o->ctx=AllocSetContextCreate(q->root,"pgadj write output",ALLOCSET_DEFAULT_SIZES);
    o->stage=w->pass;
    old=MemoryContextSwitchTo(o->ctx);
    o->cap=Max(32,nr);o->rows=gxnew(GRow *,o->cap);
    MemoryContextSwitchTo(old);
    if(w->deletes){
        gxneed(input,"DELETE needs MATCH");
        wdelete(p,w,input);
    }
    if(!found && w->creates && nr){
        int nv=0,ne=0;
        Datum *vs,*es;
        foreach(lc,w->creates){
            WEntity *x=lfirst(lc);
            if(x->type) ne++;else nv++;
        }
        gxneed(nr<1000000/Max(1,nv+ne),"CREATE batch too large");
        vs=gxnew(Datum,nv*nr+1);es=gxnew(Datum,ne*nr+1);
        nv=ne=0;
        for(int i=0;i<nr;i++){
            GV vals[GX_MAX];
            if(input) gassign(q,input->stage,input->rows[i]->v);
            foreach(lc,w->creates){
                WEntity *x=lfirst(lc);
                wnew(p,x,x->type?es+ne++:vs+nv++);
            }
            for(int j=0;j<w->pass->n;j++) vals[j]=q->env[w->pass->cols[j].slot];
            gready(q,o,vals);
        }
        p->count[0]+=wdml(p,"vinsert",vs,nv,NULL,NULL,p->v);
        p->count[1]+=wdml(p,"einsert",es,ne,NULL,NULL,p->e);
        wrefresh(p);
    }else if(input){
        for(int i=0;i<nr;i++) gready(q,o,input->rows[i]->v);
    }
    wupdates(p,w->merge && !found?w->oncreate:w->updates,o);
    if(input) MemoryContextDelete(input->ctx);
    return o;
}

/* A subsequent input key may match a row just created by this MERGE.
 * Execute the same bound stage for each input against the refreshed
 * graph. A borrowed one-row view avoids repeating projection/filters. */
static GOutput *wmerge_rows(WPlan *p,WStep *w,GOutput *input)
{
    GQuery *q=p->q;
    GOutput *out=gxnew(GOutput,1);
    out->stage=w->pass;
    out->ctx=AllocSetContextCreate(q->root,"pgadj MERGE rows",ALLOCSET_DEFAULT_SIZES);
    out->cap=Max(input->n,32);
    out->rows=MemoryContextAlloc(out->ctx,sizeof(GRow *)*out->cap);
    for(int i=0;i<input->n;i++){
        GOutput one={.stage=input->stage,.rows=input->rows+i,.n=1,.cap=1};
        GOutput *rows;
        CHECK_FOR_INTERRUPTS();
        one.ctx=AllocSetContextCreate(q->root,"pgadj MERGE input",ALLOCSET_SMALL_SIZES);
        rows=wapply(p,w,grun(q,w->read,&one));
        for(int j=0;j<rows->n;j++) gready(q,out,rows->rows[j]->v);
        MemoryContextDelete(rows->ctx);
    }
    MemoryContextDelete(input->ctx);
    return out;
}

#include "gx_write_lock.inc"

static List *wcompile(WPlan *p,GQuery *q,GInfo *info,List *clauses,Datum *args)
{
    List *steps;
    q->root=CurrentMemoryContext;
    q->tmp=AllocSetContextCreate(q->root,"pgadj write eval",ALLOCSET_DEFAULT_SIZES);
    p->q=q;q->info=info;info->linear=true;q->writing=true;
    initStringInfo(&q->ops);initStringInfo(&q->choices);
    gx_params(q,DatumGetJsonbP(args[2]));
    gmodel(q,args[0]);
    p->binding=gx_validated_binding(q->db);
    p->binding.profile=info;
    steps=wbind(q,clauses);
    return steps;
}

#include "gx_write_struct.inc"

/* The unified API returns typed rows, never the legacy summary envelope.
 * Form each row while the writer snapshot is valid. The finished tuples live
 * under the CustomScan, outside the lifetime of the SPI connection. */
static void wreturn(GQuery *result,GQuery *writer,GOutput *o)
{
    TupleDesc d=result->desc;
    bool *nulls=gxnew(bool,d->natts);
    Datum *values=gxnew(Datum,d->natts);
    MemoryContext old;
    gxneed(d->natts==o->stage->nout,"result column count mismatch");
    result->ntuples=o->n;
    result->tuples=MemoryContextAlloc(result->root,sizeof(HeapTuple)*Max(1,o->n));
    for(int i=0;i<o->n;i++){
        MemoryContextReset(result->tmp);
        old=MemoryContextSwitchTo(result->tmp);
        for(int j=0;j<d->natts;j++)
            values[j]=gout(writer,o->rows[i]->v[j],TupleDescAttr(d,j)->atttypid,&nulls[j]);
        MemoryContextSwitchTo(result->root);
        result->tuples[i]=heap_form_tuple(d,values,nulls);
        MemoryContextSwitchTo(old);
        CHECK_FOR_INTERRUPTS();
    }
}

static void gx_run_write(Datum *args,TupleTableSlot *slot,GInfo *info,GQuery *typed,List *clauses)
{
    WPlan p={.graph=args[0]};
    GQuery *q=gxnew(GQuery,1);
    List *steps;
    ListCell *cell;
    GOutput *o=NULL;
    StringInfoData result;
    Oid type=TEXTOID;
    bool returns=false,point,structure,counter;
    int skip=-1;
    WTargets locks={0};
    admin_only();
    gxneed(!IsolationUsesXactSnapshot() && !XactReadOnly,"use a writable READ COMMITTED transaction");
    gxneed((typed || slot->tts_tupleDescriptor->natts==6) && VARSIZE_ANY_EXHDR(DatumGetTextPP(args[1]))<=65536,
           "invalid write request");
    if(SPI_connect()!=SPI_OK_CONNECT) invalid("pgadj: write SPI connection");
    q->info=info;
    if(!clauses) clauses=gp_parse(TextDatumGetCString(args[1]),q);
    counter=wcounter_create(clauses);
    point=counter || (wshared_shape(clauses) && !wbulk_input(clauses,DatumGetJsonbP(args[2])));
    structure=!point && wstructure(clauses);
    if(SPI_execute_with_args((point || structure)?
                             "SELECT pg_catalog.pg_advisory_xact_lock_shared(1415009,pg_catalog.hashtext($1))":
                             "SELECT pg_catalog.pg_advisory_xact_lock(1415009,pg_catalog.hashtext($1))",
                             1,&type,args,NULL,false,0)!=SPI_OK_SELECT)
        invalid("pgadj: cannot acquire graph lock");
    PushCopiedSnapshot(GetTransactionSnapshot());
    steps=wcompile(&p,q,info,clauses,args);
    p.v=table_open(q->graph.heap,RowExclusiveLock);
    p.e=table_open(q->graph.edges,RowExclusiveLock);
    if(!point || counter) wsequences(&p);
    if(counter && !OidIsValid(p.vseq)){
        wpromote(&p);
        steps=wreopen(&p,clauses,args,&o);
        q=p.q;
        point=false;
    }
    if(point){
        instr_time start;
        INSTR_TIME_SET_CURRENT(start);
        locks=wprelock(&p,steps);
        info->prelock_us+=welapsed(start);
        /* Do not reuse projection caches or previously computed values. */
        q=gxnew(GQuery,1);
        steps=wcompile(&p,q,info,clauses,args);
        p.binding.prelocked=!locks.large;
        gxneed(q->graph.heap==RelationGetRelid(p.v) && q->graph.edges==RelationGetRelid(p.e),
               "graph identity changed");
    }else if(structure){
        instr_time start;
        INSTR_TIME_SET_CURRENT(start);
        steps=wstruct_lock(&p,steps,clauses,args,&o,&skip);
        q=p.q;
        info->prelock_us+=welapsed(start);
        wstage_edge_set(&p,steps,skip,o);
    }
    foreach(cell,steps){
        WStep *w=lfirst(cell);
        int index=foreach_current_index(cell);
        if(index<skip) continue;
        if(w->merge && o && o->n>1){
            o=wmerge_rows(&p,w,o);
            returns=false;
            continue;
        }
        if(w->read && index!=skip){
            instr_time start;
            INSTR_TIME_SET_CURRENT(start);
            o=grun(q,w->read,o);
            info->prefix_us+=welapsed(start);
        }
        if(point && w->updates) wverify_targets(q,w,o,&locks);
        if(w->pass) o=wapply(&p,w,o);
        returns=w->returns;
    }
    if(p.allocated){
        char *sql=psprintf("INSERT INTO pgadj.write_ids VALUES (" INT64_FORMAT "," INT64_FORMAT "," INT64_FORMAT ") "
                  "ON CONFLICT(generation) DO UPDATE SET vid=excluded.vid,eid=excluded.eid",
                  q->graph.generation,p.vid,p.eid);
        if(SPI_execute(sql,false,0)!=SPI_OK_INSERT) invalid("pgadj: allocator publication");
    }
    if(typed){
        if(returns) wreturn(typed,q,o);
        info->ops=MemoryContextStrdup(typed->root,q->ops.data);
        info->choices="Eager write barriers";
        gx_close(q->db);
        table_close(p.v,NoLock);table_close(p.e,NoLock);
        PopActiveSnapshot();
        SPI_finish();
        return;
    }
    initStringInfo(&result);
    appendStringInfoChar(&result,'[');
    if(returns) for(int i=0;i<o->n;i++){
        appendStringInfoString(&result,i?",[":"[");
        for(int j=0;j<o->stage->nout;j++){
            if(j) appendStringInfoChar(&result,',');
            gx_json(&result,o->rows[i]->v[j]);
        }
        appendStringInfoChar(&result,']');
    }
    appendStringInfoChar(&result,']');
    gx_close(q->db);
    table_close(p.v,NoLock);table_close(p.e,NoLock);
    PopActiveSnapshot();
    {
        char *ops=SPI_palloc(q->ops.len+1),*buf=SPI_palloc(result.len+1);
        strcpy(ops,q->ops.data);strcpy(buf,result.data);
        SPI_finish();
        info->ops=ops;info->choices="Eager write barriers";
        for(int i=0;i<5;i++) slot->tts_values[i]=Int64GetDatum(p.count[i]);
        slot->tts_values[5]=DirectFunctionCall1(jsonb_in,CStringGetDatum(buf));
        memset(slot->tts_isnull,0,6*sizeof(bool));
    }
}

void gx_write(Datum *args,TupleTableSlot *slot,GInfo *info)
{
    gx_run_write(args,slot,info,NULL,NIL);
}
