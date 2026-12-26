/* Narrow structural writes. Reserve endpoint rows in VID order before
 * deciding whether a relationship exists. A relation row lock alone cannot
 * protect the negative result of a MERGE. Never perform DML in discovery. */
typedef struct WScope {
    int index;
    int64 src,dst,eid;
} WScope;

/* A counter followed by creation of one new vertex needs a row lock
 * on the counter, not a graph-wide lock. Use the existing SET protocol. */
static bool wcounter_create(List *clauses)
{
    int n=list_length(clauses)-1;
    List *paths;
    if(n && is_ag_node(list_nth(clauses,n-1),cypher_return)) n--;
    if(n!=4 || !is_ag_node(linitial(clauses),cypher_match) ||
       !is_ag_node(lsecond(clauses),cypher_set) ||
       !is_ag_node(lthird(clauses),cypher_with) ||
       !is_ag_node(list_nth(clauses,3),cypher_create)) return false;
    paths=((cypher_create *)list_nth(clauses,3))->pattern;
    return list_length(paths)==1 && list_length(((cypher_path *)linitial(paths))->path)==1;
}

/* Reject multi-write statements up front. A preceding bare node MERGE
 * is a lookup only if discovery proves the node already exists. */
static bool wstructure(List *clauses)
{
    int n=list_length(clauses)-1,i=0;
    Node *last;
    if(n && is_ag_node(list_nth(clauses,n-1),cypher_return)) n--;
    if(n==1 && is_ag_node(linitial(clauses),cypher_create)){
        List *paths=((cypher_create *)linitial(clauses))->pattern;
        return list_length(paths)==1 && list_length(((cypher_path *)linitial(paths))->path)==1;
    }
    while(i<n && is_ag_node(list_nth(clauses,i),cypher_match)) i++;
    if(i==0 || i==n) return false;
    if(i<n && is_ag_node(list_nth(clauses,i),cypher_with)) i++;
    if(i>=n) return false;
    last=list_nth(clauses,i);
    if(is_ag_node(last,cypher_delete)){
        cypher_delete *d=(cypher_delete *)last;
        return i+1==n && !d->detach && list_length(d->exprs)==1;
    }
    if(is_ag_node(last,cypher_merge)){
        cypher_merge *m=(cypher_merge *)last;
        if(list_length(((cypher_path *)m->path)->path)==1){
            if(m->on_match || m->on_create || ++i>=n) return false;
            last=list_nth(clauses,i);
        }
    }
    if(is_ag_node(last,cypher_merge)){
        cypher_merge *m=(cypher_merge *)last;
        if(list_length(((cypher_path *)m->path)->path)!=3) return false;
    }else if(is_ag_node(last,cypher_create)){
        List *paths=((cypher_create *)last)->pattern;
        if(list_length(paths)!=1 || list_length(((cypher_path *)linitial(paths))->path)!=3)
            return false;
    }else return false;
    return ++i==n || (i+1==n && is_ag_node(list_nth(clauses,i),cypher_set));
}

static bool wtarget_only(List *updates,int slot)
{
    ListCell *lc;
    foreach(lc,updates) if(((WSet *)lfirst(lc))->slot!=slot) return false;
    return true;
}

/* Only the re-bound single-edge path. Keep the SET projection, but stage
 * its value on the new relationship before building the heap tuple. Never
 * move an expression that might observe the new edge or a second input.
 * The original INSERT writes NULL, which must itself be legal. */
static void wstage_edge_set(WPlan *p,List *steps,int index,GOutput *input)
{
    WStep *create,*set;
    WEntity *edge;
    WSet *u;
    TupleDesc desc=RelationGetDescr(p->e);
    Form_pg_attribute attr;
    List *indexes;
    ListCell *lc;
    if(index<0 || index+1>=list_length(steps) || !input || input->n!=1) return;
    create=list_nth(steps,index);
    set=list_nth(steps,index+1);
    if(create->merge || list_length(create->creates)!=1 || list_length(set->updates)!=1) return;
    edge=linitial(create->creates);
    u=linitial(set->updates);
    if(!edge->type || edge->props || !edge->type->att || edge->slot!=u->slot ||
       u->patch || !u->val || u->val->op!=X_CONST || u->val->constant.tag!=GINT ||
       !gxstr(edge->type->field,u->key)) return;
    attr=TupleDescAttr(desc,edge->type->att-1);
    if(attr->atttypid!=INT8OID || attr->attnotnull || attr->attgenerated ||
       (desc->constr && (desc->constr->num_check || desc->constr->has_generated_stored ||
                         desc->constr->has_generated_virtual))) return;
    /* Additional unique, partial or expression indexes could observe the
     * intermediate NULL. The binding index only includes this column. */
    indexes=RelationGetIndexList(p->e);
    foreach(lc,indexes){
        Oid oid=lfirst_oid(lc);
        if(oid!=p->binding.ei && oid!=RelationGetPrimaryKeyIndex(p->e,false)){
            list_free(indexes);
            return;
        }
    }
    list_free(indexes);
    edge->initial_set=u->val;
    set->updates=NIL;
}

/* Only a single relationship or a single entity deletion. Do not silently
 * turn a multi-match, DETACH or a change to another entity into a point write. */
static bool wscope(WPlan *p,List *steps,WScope *s,GOutput **out)
{
    GQuery *q=p->q;
    GOutput *o=NULL;
    ListCell *lc;
    foreach(lc,steps){
        WStep *w=lfirst(lc);
        WEntity *x=NULL;
        if(w->read) o=grun(q,w->read,o);
        *out=o;
        /* An empty MATCH cannot supply a write target. Keep its materialized
         * input and let the usual tail produce any zero-count aggregate. */
        if(o && !o->n && !w->pass) continue;
        if(o && !o->n && w->deletes){
            s->index=foreach_current_index(lc);
            return true;
        }
        if(!o || o->n!=1) return false;
        if(!w->pass) continue;
        gassign(q,o->stage,o->rows[0]->v);
        s->index=foreach_current_index(lc);
        if(w->deletes){
            GExpr *expr=linitial(w->deletes);
            GV target;
            if(expr->op!=X_VAR) return false;
            target=q->env[expr->slot];
            if(target.tag==GNODE) s->src=target.i;
            else if(target.tag==GREL){
                s->src=target.e->src;s->dst=target.e->dst;s->eid=target.e->id;
            }else return false;
            return true;
        }
        if(list_length(w->creates)!=1) return false;
        x=linitial(w->creates);
        if(!x->type){
            if(!w->merge || w->updates || w->oncreate || q->env[x->slot].tag!=GNODE)
                return false;
            continue;
        }
        if(!wtarget_only(w->oncreate,x->slot) || !wtarget_only(w->updates,x->slot))
            return false;
        if(s->index+1<list_length(steps)){
            WStep *next=list_nth(steps,s->index+1);
            if(!wtarget_only(next->updates,x->slot)) return false;
        }
        if(q->env[x->left].tag!=GNODE || q->env[x->right].tag!=GNODE) return false;
        s->src=q->env[x->left].i;s->dst=q->env[x->right].i;
        if(w->merge && q->env[x->slot].tag==GREL) s->eid=q->env[x->slot].e->id;
        return true;
    }
    return false;
}

/* Refresh both the PostgreSQL snapshot and the native graph binding. */
static List *wreopen(WPlan *p,List *clauses,Datum *args,GOutput **out)
{
    GInfo *info=p->q->info;
    int64 generation=p->q->graph.generation;
    List *steps;
    if(*out) MemoryContextDelete((*out)->ctx);
    *out=NULL;
    gx_close(p->q->db);
    PopActiveSnapshot();
    PushCopiedSnapshot(GetTransactionSnapshot());
    steps=wcompile(p,gxnew(GQuery,1),info,clauses,args);
    if(p->q->graph.heap!=RelationGetRelid(p->v) || p->q->graph.edges!=RelationGetRelid(p->e) ||
       p->q->graph.generation!=generation) wretry();
    return steps;
}

/* A successful result returns the already materialized input to the write
 * step. The caller does not re-run an optional match after this point. */
static List *wstruct_lock(WPlan *p,List *steps,List *clauses,Datum *args,
                          GOutput **o,int *skip)
{
    WScope before={0},after={0};
    Datum vids[2],eid;
    int nv;
    if(!OidIsValid(p->eseq) ||
       (!is_ag_node(linitial(clauses),cypher_create) && !wscope(p,steps,&before,o))){
        /* For example, a missing endpoint requires the full node MERGE.
         * Never wait for conversion with other shared lock holders. */
        wpromote(p);
        return wreopen(p,clauses,args,o);
    }
    if(!before.src){
        if(*o) *skip=before.index;
        p->binding.prelocked=true;
        return steps;
    }
    vids[0]=Int64GetDatum(before.src);
    vids[1]=Int64GetDatum(before.dst);
    nv=before.dst?wunique(vids,2):1;
    wlock_rows(p->v,"vid",vids,nv);
    p->q->info->write_locks+=nv;
    for(;;){
        if(before.eid){
            eid=Int64GetDatum(before.eid);
            wlock_rows(p->e,"eid",&eid,1);
            p->q->info->write_locks++;
        }
        steps=wreopen(p,clauses,args,o);
        after=(WScope){0};
        if(!wscope(p,steps,&after,o) || after.index!=before.index ||
           after.src!=before.src || after.dst!=before.dst) wretry();
        if(before.eid==after.eid) break;
        /* A concurrent MERGE won the insert. Lock that row and refresh
         * once more, so SET expressions see the latest committed values. */
        if(before.eid || !after.eid) wretry();
        before.eid=after.eid;
    }
    *skip=after.index;
    p->binding.prelocked=true;
    return steps;
}
