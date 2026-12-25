/* Snapshot-bound property cursors. Only use an index when every allowed
 * physical label/type implies its predicate. A wider index is harmless:
 * check the tuple's actual type and recheck Cypher predicates downstream. */
#include "optimizer/optimizer.h"
#include "catalog/pg_statistic.h"
#include "utils/syscache.h"
#include "utils/lsyscache.h"
#include "nodes/makefuncs.h"
#include "access/stratnum.h"

struct GRange {
    GDatabase *db;
    Relation idx;
    IndexScanDesc scan;
    TupleTableSlot *slot;
    int attr,kind_att,n,*types;
    bool edges;
    ScanDirection direction;
};

static bool
gx_proven(Relation idx,int att,int *kinds,int n)
{
    List *pred=RelationGetIndexPredicate(idx);
    if(pred==NIL) return true;
    for(int j=0;j<n;j++){
        Var *var=makeVar(1,att,INT4OID,-1,InvalidOid,0);
        Const *k=makeConst(INT4OID,-1,InvalidOid,sizeof(int32),Int32GetDatum(kinds[j]),false,true);
        Expr *eq=make_opclause(get_opfamily_member(INTEGER_BTREE_FAM_OID,INT4OID,INT4OID,BTEqualStrategyNumber),
                               BOOLOID,false,(Expr *)var,(Expr *)k,InvalidOid,InvalidOid);
        if(!predicate_implied_by(pred,list_make1(eq),false)) return false;
    }
    return n>0;
}

GRange *
gx_range_open(GDatabase *db,bool edges,int att,int strategy,int64 value,
              int *kinds,int n,bool desc)
{
    Relation heap=edges?db->r.edge:db->r.vertex;
    int kind_att=edges?db->r.keys[3]:db->latt;
    List *indexes=RelationGetIndexList(heap);
    ListCell *cell;
    Relation best=NULL;
    if(att<=0 || n<1 || TupleDescAttr(RelationGetDescr(heap),att-1)->atttypid!=INT8OID ||
       TupleDescAttr(RelationGetDescr(heap),kind_att-1)->atttypid!=INT4OID) return NULL;
    foreach(cell,indexes){
        Relation idx=index_open(lfirst_oid(cell),AccessShareLock);
        Form_pg_index i=idx->rd_index;
        if(idx->rd_rel->relam==BTREE_AM_OID && i->indisvalid && i->indisready &&
           i->indislive && !i->indcheckxmin && i->indkey.values[0]==att &&
           idx->rd_opfamily[0]==INTEGER_BTREE_FAM_OID && gx_proven(idx,kind_att,kinds,n)){
            /* Prefer the narrowest proven index. A partial index is safe
             * only if it covers every requested kind. */
            if(!best || (idx->rd_rel->relpages>0 &&
                (best->rd_rel->relpages<=0 || idx->rd_rel->relpages<best->rd_rel->relpages))){
                if(best) index_close(best,AccessShareLock);
                best=idx;
                continue;
            }
        }
        index_close(idx,AccessShareLock);
    }
    if(best){
            Relation idx=best;
            ScanKeyData key;
            GRange *r=palloc0(sizeof(*r));
            Oid op=get_opfamily_member(INTEGER_BTREE_FAM_OID,INT8OID,INT8OID,strategy);
            r->db=db;r->idx=idx;r->attr=att;r->edges=edges;r->kind_att=kind_att;
            r->n=n;r->types=kinds;
            r->direction=desc==((idx->rd_indoption[0]&INDOPTION_DESC)!=0)?
                         ForwardScanDirection:BackwardScanDirection;
            r->slot=table_slot_create(heap,NULL);
            ScanKeyInit(&key,1,strategy,get_opcode(op),Int64GetDatum(value));
            r->scan=index_beginscan(heap,idx,GetActiveSnapshot(),NULL,1,0);
            index_rescan(r->scan,&key,1,NULL,0);
            return r;
    }
    return NULL;
}

static int64
gx_column(TupleTableSlot *slot,int col)
{
    bool null;
    Datum d=slot_getattr(slot,col,&null);
    if(null) GUARD_ERROR("null range key");
    return DatumGetInt64(d);
}

bool
gx_range_next(GRange *r,int64 *id,int64 *value,GEdge *edge)
{
    GDatabase *db=r->db;
    if(!index_getnext_slot(r->scan,r->direction,r->slot)) return false;
    CHECK_FOR_INTERRUPTS();
    db->info->range_rows++;
    db->info->property_fetches++;
    if(r->edges) db->info->storage.edge_heap++;
    else db->info->storage.vertex_heap++;
    *id=0;
    *value=gx_column(r->slot,r->attr);
    {
        bool null;
        int j,kind=DatumGetInt32(slot_getattr(r->slot,r->kind_att,&null));
        if(null) return true;
        for(j=0;j<r->n;j++) if(kind==r->types[j]) break;
        if(j==r->n) return true;
        if(r->edges){
            AttrNumber *a=db->r.keys;
            edge->root=r->slot->tts_tid;
            edge->src=gx_column(r->slot,a[0]);
            edge->dst=gx_column(r->slot,a[1]);
            edge->id=gx_column(r->slot,a[2]);
            edge->loaded=true;edge->kind=kind;edge->value=*value;edge->null=false;
            *id=edge->src;
        }else *id=gx_column(r->slot,db->vatt);
    }
    return true;
}

void
gx_range_close(GRange *r)
{
    index_endscan(r->scan);
    ExecDropSingleTupleTableSlot(r->slot);
    index_close(r->idx,AccessShareLock);
    pfree(r);
}

static bool
gx_qualifies(int64 v,int strategy,int64 k)
{
    switch(strategy){
        case BTLessStrategyNumber:return v<k;
        case BTLessEqualStrategyNumber:return v<=k;
        case BTGreaterStrategyNumber:return v>k;
        default:return v>=k;
    }
}

/* Index reltuples accounts for a partial predicate. Heap MCVs/histograms
 * are marginal distributions, never proof that a range is empty. */
double
gx_range_estimate(GRange *r,int strategy,int64 key,double *population)
{
    Relation heap=r->edges?r->db->r.edge:r->db->r.vertex;
    HeapTuple tuple=SearchSysCache3(STATRELATTINH,ObjectIdGetDatum(RelationGetRelid(heap)),
                                   Int16GetDatum(r->attr),BoolGetDatum(false));
    double fraction=1./3.;
    *population=r->idx->rd_rel->reltuples;
    if(*population<0) *population=Max(1.,heap->rd_rel->reltuples);
    if(HeapTupleIsValid(tuple)){
        AttStatsSlot ss;
        double valid=1.-((Form_pg_statistic)GETSTRUCT(tuple))->stanullfrac;
        double matched=0,mass=0,hist=1./3.;
        if(get_attstatsslot(&ss,tuple,STATISTIC_KIND_MCV,InvalidOid,
                             ATTSTATSSLOT_VALUES|ATTSTATSSLOT_NUMBERS)){
            for(int i=0;i<Min(ss.nvalues,ss.nnumbers);i++){
                mass+=ss.numbers[i];
                if(gx_qualifies(DatumGetInt64(ss.values[i]),strategy,key)) matched+=ss.numbers[i];
            }
            free_attstatsslot(&ss);
        }
        if(get_attstatsslot(&ss,tuple,STATISTIC_KIND_HISTOGRAM,InvalidOid,ATTSTATSSLOT_VALUES)){
            int n=0;
            for(int i=0;i<ss.nvalues;i++)
                if(gx_qualifies(DatumGetInt64(ss.values[i]),strategy,key)) n++;
            hist=(n+0.5)/(ss.nvalues+1.);
            free_attstatsslot(&ss);
        }
        fraction=matched+Max(0.,valid-mass)*hist;
        if(RelationGetIndexPredicate(r->idx) && valid>0) fraction/=valid;
        ReleaseSysCache(tuple);
    }
    return Max(1.,*population*Min(1.,fraction));
}

/* Estimate label/type cardinality from ANALYZE. Non-MCV values share the
 * remaining mass. This statistic must never be used to exclude a match. */
double
gx_population(GDatabase *db,bool edges,int kind)
{
    Relation heap=edges?db->r.edge:db->r.vertex;
    int att=edges?db->r.keys[3]:db->latt;
    HeapTuple tuple=SearchSysCache3(STATRELATTINH,ObjectIdGetDatum(RelationGetRelid(heap)),
                                   Int16GetDatum(att),BoolGetDatum(false));
    double size=Max(1.,heap->rd_rel->reltuples),fraction=1.;
    if(HeapTupleIsValid(tuple)){
        Form_pg_statistic st=(Form_pg_statistic)GETSTRUCT(tuple);
        double rest=1.-st->stanullfrac;
        double distinct=st->stadistinct<0?-st->stadistinct*size:st->stadistinct;
        AttStatsSlot ss;
        fraction=-1.;
        if(get_attstatsslot(&ss,tuple,STATISTIC_KIND_MCV,InvalidOid,
                             ATTSTATSSLOT_VALUES|ATTSTATSSLOT_NUMBERS)){
            for(int i=0;i<Min(ss.nvalues,ss.nnumbers);i++){
                if(DatumGetInt32(ss.values[i])==kind) fraction=ss.numbers[i];
                rest-=ss.numbers[i];distinct--;
            }
            free_attstatsslot(&ss);
        }
        if(fraction<0) fraction=Max(0.,rest)/Max(1.,distinct);
        ReleaseSysCache(tuple);
    }
    return Max(1.,fraction*size);
}

bool
gx_hot_field(GDatabase *db,bool edges,int att)
{
    return att>0 && (edges?(int)(coverage(&db->r.meta)>>16):db->r.meta.vertex_attr)==att;
}
