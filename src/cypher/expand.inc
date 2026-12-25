/* Native read binding, included by point.c. The relational side owns seed
 * lookup, sort and aggregate. One correlated RTE is the entire traversal. */
static void
read_graph_binding(int64 generation,const Datum *graph,Datum *out)
{
    static const char *cols[]={"node","graph_id","generation","v","e","layout","maxvid",
        "rxd","dense","cover","vertex_attr","vi","ei","node_include","file_ids","signature"};
    static const Oid types[]={OIDOID,INT8OID,INT8OID,OIDOID,OIDOID,INT4OID,INT8OID,
        OIDOID,OIDOID,INT4OID,INT4OID,OIDOID,OIDOID,TEXTARRAYOID,OIDARRAYOID,TEXTOID};
    ScanKeyData key;
    TableScanDesc scan;
    TupleTableSlot *slot;
    Relation r;
    admin_only();
    r=catalog_open("registry");
    slot=table_slot_create(r,NULL);
    if(graph) text_key(&key,r,"name",*graph);
    else ScanKeyInit(&key,field(r,"generation"),BTEqualStrategyNumber,F_INT8EQ,Int64GetDatum(generation));
    scan=table_beginscan(r,GetActiveSnapshot(),1,&key);
    if (!table_scan_getnextslot(scan,ForwardScanDirection,slot))
        ereport(ERROR,(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
                       errmsg("pgadj: graph generation changed, reprepare")));
    for(int i=0;i<lengthof(cols);i++) out[i]=read_field(r,slot,cols[i],types[i]);
    ExecDropSingleTupleTableSlot(slot);
    table_endscan(scan);
    table_close(r,NoLock);
}

void
pgadj_native_binding(int64 generation,Datum *out)
{
    read_graph_binding(generation,NULL,out);
}

void
pgadj_named_binding(Datum graph,Datum *out)
{
    read_graph_binding(0,&graph,out);
}

typedef struct EdgeModel {
    int64 id;
    int kind;
    char *src,*dst,*property;
} EdgeModel;

static EdgeModel
edge_model(Datum graph,const char *tag)
{
    ScanKeyData key[2];
    Relation r=catalog_open("edge_model");
    TupleTableSlot *slot=table_slot_create(r,NULL);
    TableScanDesc scan;
    EdgeModel model;
    text_key(&key[0],r,"graph_name",graph);
    text_key(&key[1],r,"label",CStringGetTextDatum(tag));
    scan=table_beginscan(r,GetActiveSnapshot(),2,key);
    require(table_scan_getnextslot(scan,ForwardScanDirection,slot),"pgadj: unknown relationship %s",tag);
    model.id=DatumGetInt64(read_field(r,slot,"model_id",INT8OID));
    model.kind=DatumGetInt32(read_field(r,slot,"type_id",INT4OID));
    model.src=TextDatumGetCString(read_field(r,slot,"source_label",TEXTOID));
    model.dst=TextDatumGetCString(read_field(r,slot,"target_label",TEXTOID));
    model.property=TextDatumGetCString(read_field(r,slot,"property_name",TEXTOID));
    ExecDropSingleTupleTableSlot(slot);
    table_endscan(scan);
    table_close(r,NoLock);
    return model;
}

static List *
model_qual(List *quals,bool edge,int64 revision)
{
    Oid type=INT8OID;
    Oid fn=LookupFuncName(list_make2(makeString("pgadj"),
                         makeString(edge?"_check_edge_model":"_check_model")),1,&type,false);
    Expr *test=(Expr *)makeFuncExpr(fn,BOOLOID,list_make1(int8_const(revision)),
                                    InvalidOid,InvalidOid,COERCE_EXPLICIT_CALL);
    return list_append_unique(quals,test);
}

static bool
has_expand(List *clauses)
{
    cypher_match *m;
    if (list_length(clauses)<3 || !is_ag_node(linitial(clauses),cypher_match)) return false;
    m=linitial(clauses);
    return list_length(m->pattern)==1 && is_ag_node(linitial(m->pattern),cypher_path) &&
           list_length(((cypher_path *)linitial(m->pattern))->path)>1;
}

static char *
variable(Node *n)
{
    ColumnRef *c;
    require(n && IsA(n,ColumnRef),"pgadj: expected variable");
    c=(ColumnRef *)n;
    require(list_length(c->fields)==1 && IsA(linitial(c->fields),String),"pgadj: invalid variable");
    return strVal(linitial(c->fields));
}

static bool
call_named(Node *n,const char *name)
{
    FuncCall *f;
    if (!n || !IsA(n,FuncCall)) return false;
    f=(FuncCall *)n;
    return list_length(f->funcname)==1 && IsA(linitial(f->funcname),String) &&
           !pg_strcasecmp(strVal(linitial(f->funcname)),name) && !f->agg_distinct;
}

static bool
excludes_source(Node *n,const char *seed,const char *dest)
{
    List *op;
    Node *a,*b;
    char *x,*y;
    if (!n || !seed || !dest) return false;
    if (is_ag_node(n,cypher_comparison_aexpr)) {
        cypher_comparison_aexpr *e=(cypher_comparison_aexpr *)n;
        op=e->name; a=e->lexpr; b=e->rexpr;
    } else if (IsA(n,A_Expr)) {
        A_Expr *e=(A_Expr *)n;
        op=e->name; a=e->lexpr; b=e->rexpr;
    } else return false;
    if (list_length(op)!=1 || !IsA(linitial(op),String) || strcmp(strVal(linitial(op)),"<>") ||
        !a || !b || !IsA(a,ColumnRef) || !IsA(b,ColumnRef)) return false;
    x=variable(a); y=variable(b);
    return (!strcmp(x,seed) && !strcmp(y,dest)) || (!strcmp(x,dest) && !strcmp(y,seed));
}

static void
unique_var(List **names_,char *name)
{
    String *k;
    if (!name) return;
    k=makeString(name);
    require(!list_member(*names_,k),"pgadj: repeated pattern variable %s",name);
    *names_=lappend(*names_,k);
}

/* No syntactic dependency on hop count or benchmark labels. */
static int
bound_int(Node *n)
{
    require(n && IsA(n,A_Const) && !((A_Const *)n)->isnull &&
            IsA(&((A_Const *)n)->val,Integer),"pgadj: expected bounded integer hop count");
    return intVal(&((A_Const *)n)->val);
}

static ParseNamespaceItem *
graph_rte(ParseState *ps,Var *seed,ExpandSpec *spec)
{
    Oid types[]={INT8OID,BYTEAOID,INTERNALOID};
    Oid fn=LookupFuncName(list_make2(makeString("pgadj"),makeString("_expand_seed")),3,types,false);
    bytea *bytes=palloc(VARHDRSZ+sizeof(*spec));
    Const *payload;
    FuncExpr *expr;
    RangeFunction *rf=makeNode(RangeFunction);
    List *cols=NIL;
    ParseNamespaceItem *ns;
    SET_VARSIZE(bytes,VARHDRSZ+sizeof(*spec));
    memcpy(VARDATA(bytes),spec,sizeof(*spec));
    payload=makeConst(BYTEAOID,-1,InvalidOid,-1,PointerGetDatum(bytes),false,false);
    expr=makeFuncExpr(fn,RECORDOID,list_make3(seed,payload,makeNullConst(INTERNALOID,-1,InvalidOid)),
                      InvalidOid,InvalidOid,COERCE_EXPLICIT_CALL);
    expr->funcretset=true;
    rf->lateral=true;
    rf->alias=makeAlias("_pgadj_expand",NIL);
    for (int i=0;i<spec->ncols;i++) {
        Oid type=spec->result[i];
        cols=lappend(cols,makeColumnDef(psprintf("g%d",i),type,-1,get_typcollation(type)));
    }
    ns=addRangeTableEntryForFunction(ps,list_make1("_expand_seed"),list_make1(expr),
                                      list_make1(cols),rf,true,true);
    addNSItemToQuery(ps,ns,true,true,false);
    return ns;
}

/* A registered key is only a lookup key, NOT a uniqueness guarantee.
 * Prove uniqueness from a live, unfiltered integer index; retain the lock
 * through planning. Heap relcache invalidation also invalidates this Query. */
static bool
single_seed(Relation heap,Point *p)
{
    Var *key=property(p,p->key);
    int label=column(p,"label_id")->varattno;
    bool one=ArrayGetNItems(ARR_NDIM(p->labels),ARR_DIMS(p->labels))==1;
    List *indices;
    ListCell *lc;
    if(key->vartype!=INT8OID && key->vartype!=INT4OID) return false;
    indices=RelationGetIndexList(heap);
    foreach(lc,indices){
        Relation idx=index_open(lfirst_oid(lc),AccessShareLock);
        Form_pg_index i=idx->rd_index;
        bool valid=i->indisunique && i->indimmediate && i->indisvalid && i->indisready &&
            i->indislive && i->indnkeyatts<=2 && idx->rd_rel->relam==BTREE_AM_OID &&
            RelationGetIndexPredicate(idx)==NIL;
        for(int j=0;valid && j<i->indnkeyatts;j++){
            int a=i->indkey.values[j];
            valid=(a==key->varattno || (one && a==label)) &&
                   idx->rd_opfamily[j]==INTEGER_BTREE_FAM_OID;
        }
        index_close(idx,valid?NoLock:AccessShareLock);
        if(valid) return true;
    }
    return false;
}


static Query *
expand_query(Point *p,Datum graph,List *clauses,RangeTblFunction *rtf)
{
    ExpandSpec spec={0};
    Point target={0};
    cypher_match *m=linitial(clauses);
    cypher_path *path=linitial(m->pattern);
    List *chain=path->path;
    cypher_node *start=linitial(chain),*dest=llast(chain);
    cypher_relationship *last_edge=NULL;
    cypher_return *ret;
    cypher_with *with=NULL;
    EdgeModel edge={0};
    int n=list_length(chain)/2,i;
    List *quals,*vars=NIL,*outputs=NIL;
    bool count=false,variable_length=false;
    ParseState *ps;
    ParseNamespaceItem *scan;
    Query *q=makeNode(Query);
    Relation rel;
    ListCell *lc;
    char *end_label=NULL;
    cypher_match seed_match=*m;
    require(n>0 && n<=EXPAND_LIMIT && list_length(chain)==2*n+1 &&
            is_ag_node(start,cypher_node) && is_ag_node(dest,cypher_node) &&
            start->label && !start->use_equals && !m->optional && !path->selector,
            "pgadj: expected a labelled seed and a bounded path");
    require((list_length(clauses)==3 || list_length(clauses)==4) && !llast(clauses) &&
            is_ag_node(list_nth(clauses,list_length(clauses)-2),cypher_return),
            "pgadj: expected MATCH, optional WITH DISTINCT and RETURN");
    ret=list_nth(clauses,list_length(clauses)-2);
    require(ret->op==SETOP_NONE && !ret->larg && !ret->rarg && !ret->skip && !ret->limit &&
            ret->items && list_length(ret->items)==rtf->funccolcount &&
            rtf->funccolcount<=EXPAND_COLS,"pgadj: unsupported expand result");
    spec.ncols=rtf->funccolcount;
    spec.version=EXPAND_VERSION;
    spec.steps=spec.lo=spec.hi=n;
    if (spec.ncols==1) {
        Node *val=((ResTarget *)linitial(ret->items))->val;
        count=call_named(val,"count") && ((FuncCall *)val)->agg_star && !((FuncCall *)val)->args;
    }
    if (list_length(clauses)==4) {
        ResTarget *item;
        require(is_ag_node(lsecond(clauses),cypher_with),"pgadj: expected WITH DISTINCT");
        with=lsecond(clauses);
        require(count && with->distinct && list_length(with->items)==1 && !with->order_by &&
                !with->limit && !with->skip && !with->where && dest->name && !ret->order_by,
                "pgadj: expected WITH DISTINCT endpoint RETURN count(*)");
        item=linitial(with->items);
        require(!strcmp(variable(item->val),dest->name) && (!item->name || !strcmp(item->name,dest->name)),
                "pgadj: DISTINCT must bind the endpoint");
    }
    p->scope=make_cypher_parsestate(NULL);
    ps=&p->scope->pstate;
    load_model(p,graph,start->label);
    spec.generation=p->generation;
    spec.heap=p->heap;
    spec.edges=p->edges;
    rel=table_open(p->heap,AccessShareLock);
    p->ns=addRangeTableEntryForRelation(ps,rel,AccessShareLock,
          makeAlias(start->name?start->name:"_pgadj_seed",NIL),false,true);
    addNSItemToQuery(ps,p->ns,true,true,true);
    unique_var(&vars,start->name);
    unique_var(&vars,path->var_name);
    if (start->name)
        p->scope->entities=list_make1(make_transform_entity(p->scope,ENT_VERTEX,(Node *)start,NULL));
    spec.exclude=excludes_source(m->where,start->name,dest->name);
    if (spec.exclude) seed_match.where=NULL;
    quals=conditions(p,start,&seed_match);
    for (i=0;i<n;i++) {
        cypher_relationship *r=list_nth(chain,i*2+1);
        cypher_node *end=list_nth(chain,i*2+2);
        ExpandStep *step=&spec.step[i];
        require(is_ag_node(r,cypher_relationship) && is_ag_node(end,cypher_node) &&
                !end->props && !end->use_equals && !r->props && !r->use_equals &&
                list_length(r->types)==1 && IsA(linitial(r->types),String),
                "pgadj: expected one relationship type per step and unfiltered endpoints");
        unique_var(&vars,r->name);
        unique_var(&vars,end->name);
        edge=edge_model(graph,strVal(linitial(r->types)));
        quals=model_qual(quals,true,edge.id);
        step->type=edge.kind;
        step->dir=r->dir<0?1:r->dir>0?0:2;
        last_edge=r;
        end_label=end->label?end->label:r->dir<0?edge.src:edge.dst;
        if (end->label) {
            Point filter={0};
            load_model(&filter,graph,end->label);
            require(ArrayGetNItems(ARR_NDIM(filter.labels),ARR_DIMS(filter.labels))==1,
                    "pgadj: explicit endpoint labels must be scalar");
            memcpy(&step->label,ARR_DATA_PTR(filter.labels),sizeof(int32));
            quals=model_qual(quals,false,filter.revision);
        }
        if (r->varlen) {
            A_Indices *bounds=(A_Indices *)r->varlen;
            require(n==1 && IsA(bounds,A_Indices) && bounds->uidx,
                    "pgadj: one bounded variable-length segment required");
            spec.lo=bound_int(bounds->lidx);
            spec.hi=bound_int(bounds->uidx);
            require(spec.lo>=1 && spec.hi>=spec.lo && spec.hi<=EXPAND_LIMIT,
                    "pgadj: hop range must be between 1 and %d",EXPAND_LIMIT);
            variable_length=true;
        }
    }
    /* Safe equivalence: a non-source endpoint reachable in 1..N has
     * a shortest, hence edge-simple, path. Never use visited-VID pruning
     * for multiplicity, an exact lower bound >1, or path projections. */
    spec.reach=with && spec.exclude && n==1 && spec.lo==1 && !dest->label;
    spec.unique_seed=spec.reach && single_seed(rel,p);
    target.ns=p->ns;
    target.scope=p->scope;
    load_model(&target,graph,end_label);
    quals=model_qual(quals,false,target.revision);
    i=0;
    foreach(lc,ret->items) {
        ResTarget *t=lfirst(lc);
        Node *x=t->val;
        char *alias=t->name;
        Oid type=INT8OID;
        if (count) spec.attr[i]=EXPAND_VID;
        else if (call_named(x,"length")) {
            FuncCall *f=(FuncCall *)x;
            require(path->var_name && list_length(f->args)==1 &&
                    !strcmp(variable(linitial(f->args)),path->var_name),"pgadj: expected named path");
            spec.attr[i]=EXPAND_LENGTH;
        } else {
            A_Indirection *ind;
            char *owner,*key;
            require(IsA(x,A_Indirection),"pgadj: expected endpoint or edge property");
            ind=(A_Indirection *)x;
            owner=variable(ind->arg);
            require(list_length(ind->indirection)==1 && IsA(linitial(ind->indirection),String),
                    "pgadj: invalid property");
            key=strVal(linitial(ind->indirection));
            if (!alias) alias=key;
            if (dest->name && !strcmp(owner,dest->name)) {
                Var *prop=property(&target,key);
                spec.attr[i]=prop->varattno;
                type=prop->vartype;
                require(prop->varcollid==get_typcollation(type),"pgadj: unsupported attribute collation");
            } else {
                require(!variable_length && last_edge->name && !strcmp(owner,last_edge->name) &&
                        !strcmp(key,edge.property) && key[0],"pgadj: unbound property %s.%s",owner,key);
                spec.attr[i]=EXPAND_PROPERTY;
                spec.edge_value=true;
            }
        }
        if (!alias) alias=psprintf("c%d",i);
        unique_var(&outputs,alias);
        require(type==list_nth_oid(rtf->funccoltypes,i) && list_nth_int(rtf->funccoltypmods,i)==-1 &&
                list_nth_oid(rtf->funccolcollations,i)==get_typcollation(type),
                "pgadj: result type mismatch at column %d",i+1);
        spec.result[i++]=type;
    }
    scan=graph_rte(ps,column(p,"vid"),&spec);
    q->commandType=CMD_SELECT;
    q->querySource=QSRC_ORIGINAL;
    q->canSetTag=true;
    q->rtable=ps->p_rtable;
    q->rteperminfos=ps->p_rteperminfos;
    q->jointree=makeFromExpr(ps->p_joinlist,(Node *)makeBoolExpr(AND_EXPR,quals,-1));
    ps->p_expr_kind=EXPR_KIND_SELECT_TARGET;
    for (i=0;i<spec.ncols;i++) {
        Node *expr=scanNSItemForColumn(ps,scan,0,psprintf("g%d",i),-1);
        if (count) {
            List *names_=list_make2(makeString("pg_catalog"),makeString("count"));
            bool dedup=with && !spec.unique_seed;
            List *args=dedup?list_make1(expr):NIL;
            FuncCall *agg=makeFuncCall(names_,args,COERCE_EXPLICIT_CALL,-1);
            agg->agg_star=!dedup;
            agg->agg_distinct=dedup;
            expr=ParseFuncOrColumn(ps,names_,args,NULL,agg,false,-1);
            q->hasAggs=true;
        }
        q->targetList=lappend(q->targetList,makeTargetEntry((Expr *)expr,i+1,
                                pstrdup(strVal(list_nth(outputs,i))),false));
    }
    foreach(lc,ret->order_by) {
        SortBy *sort=lfirst(lc);
        Node *x=sort->node;
        bool numeric=call_named(x,"toInteger");
        TargetEntry *te=NULL;
        ListCell *it;
        if (numeric) {
            FuncCall *f=(FuncCall *)x;
            require(list_length(f->args)==1,"pgadj: invalid sort key");
            x=linitial(f->args);
        }
        foreach(it,q->targetList) {
            TargetEntry *t=lfirst(it);
            if (!strcmp(t->resname,variable(x))) te=t;
        }
        require(te && (!numeric || integer_type(exprType((Node *)te->expr))),
                "pgadj: expected projected sort alias");
        q->sortClause=addTargetToSortList(ps,te,q->sortClause,q->targetList,sort);
    }
    if (ret->distinct)
        q->distinctClause=transformDistinctClause(ps,&q->targetList,q->sortClause,false);
    assign_query_collations(ps,q);
    table_close(rel,NoLock);
    free_cypher_parsestate(p->scope);
    return q;
}
