/* A read-only prefix can choose targets through an arbitrary traversal.
 * Lock physical rows in a fixed relation/key order, rebuild the prefix on
 * a fresh snapshot and reject changed target sets. No user DML precedes
 * validation. Structural writes and large sets retain the graph gate. */
/* Bound both lock-manager pressure and temporary key storage. */
#define W_LOCK_LIMIT 512
typedef struct WTargets {
    int nv,ne;
    Datum *vi,*ei;
    bool large;
} WTargets;

static bool wshared_shape(List *clauses)
{
    int writes=0;
    if(list_length(clauses)<3) return false;
    for(int i=0;i<list_length(clauses)-1;i++){
        Node *n=list_nth(clauses,i);
        if(is_ag_node(n,cypher_set)){
            if(!i || ++writes!=1) return false;
        }else if(is_ag_node(n,cypher_return)) continue;
        else if(writes || !(is_ag_node(n,cypher_match) || is_ag_node(n,cypher_unwind) ||
                            is_ag_node(n,cypher_with))) return false;
    }
    return writes==1;
}

/* A large, directly parameterized UNWIND + MATCH + SET used to execute
 * the whole prefix twice and try to promote a shared gate. Take the same
 * bulk gate up front. Keep filtered/compound statements on discovery. */
static bool wbulk_input(List *clauses,Jsonb *params)
{
    cypher_unwind *u;
    cypher_match *m;
    Node *val;
    JsonbValue key,*list;
    if(list_length(clauses)<4 || !is_ag_node(linitial(clauses),cypher_unwind) ||
       !is_ag_node(lsecond(clauses),cypher_match) ||
       !is_ag_node(lthird(clauses),cypher_set) || !JB_ROOT_IS_OBJECT(params)) return false;
    u=(cypher_unwind *)linitial(clauses);
    m=(cypher_match *)lsecond(clauses);
    val=u->target->val;
    if(m->where || !is_ag_node(val,cypher_param)) return false;
    key.type=jbvString;
    key.val.string.val=((cypher_param *)val)->name;
    key.val.string.len=strlen(key.val.string.val);
    list=findJsonbValueFromContainer(&params->root,JB_FOBJECT,&key);
    return list && list->type==jbvBinary &&
           JsonContainerIsArray(list->val.binary.data) &&
           JsonContainerSize(list->val.binary.data)>W_LOCK_LIMIT;
}

static void wretry(void)
{
    ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                   errmsg("pgadj: concurrent graph change, retry transaction")));
}

static WTargets wtargets(GQuery *q,WStep *w,GOutput *o)
{
    WTargets t={0};
    ListCell *lc;
    gxneed(o && w->updates,"invalid update scope");
    if(o->n>W_LOCK_LIMIT){t.large=true;return t;}
    t.vi=gxnew(Datum,W_LOCK_LIMIT);
    t.ei=gxnew(Datum,W_LOCK_LIMIT);
    for(int i=0;i<o->n;i++){
        gassign(q,o->stage,o->rows[i]->v);
        foreach(lc,w->updates){
            WSet *u=lfirst(lc);
            GV x=q->env[u->slot];
            if(!x.tag) continue;
            if(x.tag!=GNODE && x.tag!=GREL) invalid("pgadj: property requires entity");
            if(t.nv+t.ne==W_LOCK_LIMIT){t.large=true;return t;}
            if(x.tag==GNODE) t.vi[t.nv++]=Int64GetDatum(x.i);
            else t.ei[t.ne++]=Int64GetDatum(x.e->id);
        }
    }
    t.nv=wunique(t.vi,t.nv);
    t.ne=wunique(t.ei,t.ne);
    return t;
}

static void wlock_rows(Relation r,const char *key,Datum *ids,int n)
{
    Oid type=INT8ARRAYOID;
    Datum arg;
    char *sql;
    if(!n) return;
    arg=PointerGetDatum(construct_array(ids,n,INT8OID,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE));
    sql=psprintf("SELECT %s FROM ONLY %s WHERE %s=ANY($1) ORDER BY %s FOR UPDATE",
                 key,wtable(r),key,key);
    if(SPI_execute_with_args(sql,1,&type,&arg,NULL,false,0)!=SPI_OK_SELECT ||
       SPI_processed!=(uint64)n) wretry();
}

static void wpromote(WPlan *p)
{
    Oid gt=TEXTOID;
    bool z;
    if(SPI_execute_with_args("SELECT pg_catalog.pg_try_advisory_xact_lock(1415009,pg_catalog.hashtext($1))",
                             1,&gt,&p->graph,NULL,false,0)!=SPI_OK_SELECT ||
       !DatumGetBool(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,1,&z)) || z)
        wretry();
}

static WTargets wprelock(WPlan *p,List *steps)
{
    GQuery *q=p->q;
    GOutput *o=NULL;
    WTargets locks={0};
    ListCell *cell;
    foreach(cell,steps){
        WStep *w=lfirst(cell);
        if(w->pass){
            if(!w->updates) break;
            locks=wtargets(q,w,o);
            break;
        }
        gxneed(w->read && !w->pass,"unexpected write in lock discovery");
        o=grun(q,w->read,o);
    }
    if(locks.large){
        wpromote(p);
    }else{
        wlock_rows(p->v,"vid",locks.vi,locks.nv);
        wlock_rows(p->e,"eid",locks.ei,locks.ne);
        q->info->write_locks+=locks.nv+locks.ne;
    }
    if(o) MemoryContextDelete(o->ctx);
    gx_close(q->db);
    PopActiveSnapshot();
    PushCopiedSnapshot(GetTransactionSnapshot());
    return locks;
}

static void wverify_targets(GQuery *q,WStep *w,GOutput *o,const WTargets *locks)
{
    WTargets now;
    if(locks->large) return;
    now=wtargets(q,w,o);
    if(now.large || now.nv!=locks->nv || now.ne!=locks->ne ||
       memcmp(now.vi,locks->vi,now.nv*sizeof(Datum)) ||
       memcmp(now.ei,locks->ei,now.ne*sizeof(Datum))) wretry();
}
