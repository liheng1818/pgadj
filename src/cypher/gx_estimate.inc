/* Coarse SQL planner estimate. No bound slots, database handles, parameter
 * values or parser-owned nodes can survive this planning invocation. The
 * per-frontier estimator below supersedes these priors at execution time. */
static bool
ge_aggregate(Node *a)
{
    FuncCall *f;
    const char *n;
    if(!IsA(a,FuncCall)) return false;
    f=(FuncCall *)a;
    if(list_length(f->funcname)!=1 || !IsA(linitial(f->funcname),String)) return false;
    n=strVal(linitial(f->funcname));
    return !pg_strcasecmp(n,"count") || !pg_strcasecmp(n,"collect") ||
           !pg_strcasecmp(n,"min") || !pg_strcasecmp(n,"max") || !pg_strcasecmp(n,"sum") || !pg_strcasecmp(n,"avg");
}
GEstimate
gx_estimate(Datum textarg)
{
    MemoryContext tmp=AllocSetContextCreate(CurrentMemoryContext,"pgadj shape",ALLOCSET_SMALL_SIZES);
    MemoryContext old=MemoryContextSwitchTo(tmp);
    GEstimate e={.rows=1,.work=1,.known=true};
    List *clauses;
    ListCell *cell;
    bool barrier=false;
    gxneed(VARSIZE_ANY_EXHDR(DatumGetTextPP(textarg))<=65536,"Cypher too large");
    clauses=gp_parse(TextDatumGetCString(textarg),NULL);
    foreach(cell,clauses){
        Node *a=lfirst(cell),*limit=NULL;
        List *items=NIL,*order=NIL;
        ListCell *j;
        bool distinct=false,agg=false,group=false;
        if(!a) break;
        if(is_ag_node(a,cypher_match)){
            cypher_match *m=(cypher_match *)a;
            double input=e.rows;
            foreach(j,m->pattern){
                cypher_path *p=lfirst(j);
                ListCell *item;
                if(!is_ag_node(p,cypher_path)) continue;
                foreach(item,p->path){
                    Node *part=lfirst(item);
                    if(is_ag_node(part,cypher_node)){
                        cypher_node *v=(cypher_node *)part;
                        if(item==list_head(p->path) && v->label && !v->props)
                            e.rows=Min(1e7,e.rows*128);
                        e.work+=e.rows;
                    }else if(is_ag_node(part,cypher_relationship)){
                        cypher_relationship *r=(cypher_relationship *)part;
                        double fanout=(r->dir?4.:8.)*Max(1,list_length(r->types));
                        if(r->varlen) fanout*=fanout;
                        e.work+=e.rows*fanout;
                        if(!p->selector) e.rows=Min(1e7,e.rows*fanout);
                        if(barrier) e.adaptive=true;
                    }
                }
            }
            if(m->where) e.rows=Max(1.,e.rows*0.33);
            if(m->optional) e.rows=Max(e.rows,input);
            continue;
        }
        if(is_ag_node(a,cypher_unwind)){
            e.rows=Min(1e7,e.rows*8);e.work+=e.rows;continue;
        }
        if(is_ag_node(a,cypher_with)){
            cypher_with *w=(cypher_with *)a;
            items=w->items;order=w->order_by;limit=w->limit;distinct=w->distinct;
            barrier=true;
        }else if(is_ag_node(a,cypher_return)){
            cypher_return *t=(cypher_return *)a;
            items=t->items;order=t->order_by;limit=t->limit;distinct=t->distinct;
        }
        foreach(j,items){
            ResTarget *t=lfirst(j);
            if(IsA(t,ResTarget) && ge_aggregate(t->val)) agg=true;
            else group=true;
        }
        e.work+=e.rows*(1+list_length(items)*0.25);
        if(agg && !group) e.rows=1;
        else if(agg || distinct) e.rows=Max(1.,sqrt(e.rows));
        if(order) e.work+=e.rows*log2(1+e.rows);
        if(limit && IsA(limit,A_Const)){
            A_Const *v=(A_Const *)limit;
            if(!v->isnull && IsA(&v->val,Integer))
                e.rows=Min(e.rows,Max(1,intVal(&v->val)));
        }
    }
    MemoryContextSwitchTo(old);
    MemoryContextDelete(tmp);
    return e;
}
