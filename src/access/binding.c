/* Two real index registrations, coordinated builds fill the private Node Store.
 * Only a coordinated CREATE can initialize the per-heap binding. */
#include "graph.h"
#include "access/amapi.h"
#include "utils/array.h"
#include "access/genam.h"
#include "access/tableam.h"
#include "executor/spi.h"
#include "utils/lsyscache.h"
#include "utils/builtins.h"
#include "catalog/namespace.h"
#include "nodes/execnodes.h"

typedef struct BuildToken {
    Oid heap;
    int role;
    int64 graph;
    int64 gen;
    const char *name;
    bool used;
    int layout;
    uint32 cover,vertex_attr;
    int64 maxvid;
    Oid node,vertex,xd,dense;
    AttrNumber extra[3];
} BuildToken;

static BuildToken *active;

static void count_root(Relation i,ItemPointer tid,Datum *v,bool *nulls,bool live,void *arg)
{
    uint64 *n=arg;
    (*n)++;
}
static IndexBuildResult *
build(Relation t,Relation i,IndexInfo *info)
{
    uint64 roots=0;
    IndexBuildResult *out=palloc0(sizeof(*out));
    if(!active || active->used || RelationGetRelid(t)!=active->heap ||
       strcmp(RelationGetRelationName(i),active->name) || info->ii_Concurrent ||
       info->ii_Predicate || info->ii_Expressions ||
       info->ii_NumIndexAttrs!=(active->role==VERTEX_BIND?2+(active->vertex_attr!=0)+(active->extra[0]?3:0):4+(active->cover!=0)) ||
       (active->role==VERTEX_BIND && active->vertex_attr &&
        info->ii_IndexAttrNumbers[2]!=active->vertex_attr) ||
       (active->role==EDGE_BIND && active->cover &&
        info->ii_IndexAttrNumbers[4]!=(active->cover>>16)))
        GUARD_ERROR("build or REINDEX requires coordinated graph rebuild");
    active->used=true;
    if(active->layout)
        out->heap_tuples=graph_build_nodes(t,i,info,active->node,active->graph,active->gen,
                                           active->role,active->layout,active->vertex,active->xd,active->dense,&roots,active->extra);
    else
        out->heap_tuples=table_index_build_scan(t,i,info,true,true,count_root,&roots,NULL);
    graph_meta_init(i,active->graph,active->gen,active->role,active->heap,roots,active->layout,active->maxvid,active->cover,active->vertex_attr);
    if(active->layout && active->role==VERTEX_BIND)
        pgadj_link_vertex(i,active->node);
    out->index_tuples=0; /* no planner paths yet */
    return out;
}
static bool deny_insert(Relation i,Datum *v,bool *n,ItemPointer tid,Relation h,
                        IndexUniqueCheck c,bool unchanged,IndexInfo *info)
{
    if(pgadj_capture(i,h,v,n,tid)) return false;
    GUARD_ERROR("frozen graph, unbind before writing");
}
static void deny_empty(Relation i){GUARD_ERROR("no unlogged graph binding");}
static IndexBulkDeleteResult *
clean(IndexVacuumInfo *info,IndexBulkDeleteResult *s)
{
    if(!info->analyze_only && info->heaprel)
        pgadj_vacuum_inline(info->index,info->heaprel);
    if(!s) s=palloc0(sizeof(*s));
    s->num_pages=RelationGetNumberOfBlocks(info->index);
    s->num_index_tuples=0;
    return s;
}
static IndexBulkDeleteResult *
bulk(IndexVacuumInfo *info,IndexBulkDeleteResult *s,IndexBulkDeleteCallback cb,void *state)
{
    /* Bulk delete can run many times before the visibility map is ready. */
    if(!s) s=palloc0(sizeof(*s));
    s->num_pages=RelationGetNumberOfBlocks(info->index);
    return s;
}
static bool valid(Oid op){return true;}
static void cost(struct PlannerInfo *r,struct IndexPath *p,double n,Cost *a,Cost *b,
                 Selectivity *sel,double *corr,double *pages)
{
    *a=*b=1.e30; *sel=1; *corr=0; *pages=1;
}
PG_FUNCTION_INFO_V1(pgadj_bind_handler);
Datum
pgadj_bind_handler(PG_FUNCTION_ARGS)
{
    IndexAmRoutine *am=makeNode(IndexAmRoutine);
    am->amstrategies=1;
    am->amcanmulticol=true;
    am->amcaninclude=true;
    am->ambuild=build;
    am->ambuildempty=deny_empty;
    am->aminsert=deny_insert;
    am->ambulkdelete=bulk;
    am->amvacuumcleanup=clean;
    am->amvalidate=valid;
    am->amcostestimate=cost;
    PG_RETURN_POINTER(am);
}

PG_FUNCTION_INFO_V1(pgadj_make_binding);
Datum
pgadj_make_binding(PG_FUNCTION_ARGS)
{
    BuildToken tok={0};
    Oid ns,id;
    const char *q;
    admin_only();
    tok.heap=PG_GETARG_OID(0);
    tok.graph=PG_GETARG_INT64(1);
    tok.gen=PG_GETARG_INT64(2);
    tok.role=PG_GETARG_INT32(3);
    tok.node=PG_GETARG_OID(4);
    tok.layout=PG_GETARG_INT32(5);
    tok.maxvid=PG_GETARG_INT64(6);
    tok.vertex=PG_GETARG_OID(7);
    tok.xd=PG_GETARG_OID(8);
    tok.dense=PG_GETARG_OID(9);
    tok.cover=PG_GETARG_INT32(10);
    tok.vertex_attr=PG_GETARG_INT32(11);
    if(tok.vertex_attr>MaxHeapAttributeNumber || (!tok.layout && tok.vertex_attr))
        GUARD_ERROR("invalid vertex include");
    if(!valid_cover(tok.cover) || (!tok.layout && tok.cover) || tok.layout<CONTROL || tok.layout>W64 || active || (tok.role!=VERTEX_BIND && tok.role!=EDGE_BIND) ||
       tok.gen<=0 || tok.graph<=0)
        GUARD_ERROR("invalid build request");
    ns=get_rel_namespace(tok.heap);
    if(!OidIsValid(ns)) GUARD_ERROR("missing bound heap");
    tok.name=psprintf("pgadj_%s_" INT64_FORMAT,tok.role==VERTEX_BIND?"v":"e",tok.gen);
    q=psprintf("CREATE INDEX %s ON %s USING pgadj_bind (%s)",tok.name,
               quote_qualified_identifier(get_namespace_name(ns),get_rel_name(tok.heap)),
               tok.role==VERTEX_BIND?"vid,label_id":"src,dst,eid,type_id");
    if(tok.role==VERTEX_BIND ? tok.vertex_attr!=0 : tok.cover!=0){
        AttrNumber attr=tok.role==VERTEX_BIND ? tok.vertex_attr : tok.cover>>16;
        if(get_atttype(tok.heap,attr)!=INT8OID) GUARD_ERROR("expected bigint included property");
        q=psprintf("%s INCLUDE (%s)",q,quote_identifier(get_attname(tok.heap,attr,false)));
    }
    if(PG_NARGS()==13){
        ArrayType *a=PG_GETARG_ARRAYTYPE_P(12);
        if(ARR_NDIM(a)>0){
            Datum *names;
            bool *nulls;
            int count,j;
            const char *extras="";
            deconstruct_array(a,TEXTOID,-1,false,TYPALIGN_INT,&names,&nulls,&count);
            if(!tok.layout || count!=3) GUARD_ERROR("expected three stored vertex columns");
            for(j=0;j<3;j++){
                AttrNumber col;
                Oid typ;
                const char *name;
                if(nulls[j]) GUARD_ERROR("null NODE column");
                name=TextDatumGetCString(names[j]);
                col=get_attnum(tok.vertex,name);
                typ=col>0 ? get_atttype(tok.vertex,col) : InvalidOid;
                if((!j && typ!=INT8OID) || (j && typ!=TEXTOID && typ!=VARCHAROID))
                    GUARD_ERROR("NODE payload expects bigint and two text/varchar columns");
                tok.extra[j]=col;
                extras=psprintf("%s%s%s",extras,j ? "," : "",quote_identifier(name));
            }
            if(tok.role==VERTEX_BIND){
                if(tok.vertex_attr) q=psprintf("%.*s,%s)",(int)strlen(q)-1,q,extras);
                else q=psprintf("%s INCLUDE (%s)",q,extras);
            }
        }
    }
    if(SPI_connect()!=SPI_OK_CONNECT) elog(ERROR,"cannot enter SPI");
    PG_TRY();
    {
        active=&tok;
        if(SPI_execute(q,false,0)!=SPI_OK_UTILITY || !tok.used)
            GUARD_ERROR("binding was not built");
    }
    PG_FINALLY();
    {
        active=NULL;
    }
    PG_END_TRY();
    SPI_finish();
    id=get_relname_relid(tok.name,ns);
    if(!OidIsValid(id)) GUARD_ERROR("binding missing after build");
    PG_RETURN_OID(id);
}
