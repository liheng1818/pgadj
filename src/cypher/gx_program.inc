/* Pure C read pipeline. AST and operator objects stay in the scan context.
 * Slot indexes never cross a prepared statement execution or a rescan. */
#include "program.h"
#include "common/hashfn.h"
#include "common/int.h"
#include "utils/timestamp.h"
#include "utils/float.h"
#include "utils/hsearch.h"
#include "utils/typcache.h"
#include "utils/memutils.h"
#include "funcapi.h"
#include "catalog/pg_type.h"
#include "utils/syscache.h"
#include <math.h>
#include "mb/pg_wchar.h"
#define GX_SLOTS 256
#define GX_MAX 64
#define GX_DEPTH 128
#define gxneed(c,...) do{if(!(c)) invalid("pgadj pipeline: " __VA_ARGS__);}while(0)
#define gxnew(T,n) ((T *)palloc0(sizeof(T)*(n)))
#define gxstr(a,b) (strcmp((a),(b))==0)
#include "common/pg_prng.h"
typedef struct GSpan GSpan;
typedef struct GTemporal GTemporal;
typedef struct GV GV;
typedef struct GList GList;
typedef struct GExpr GExpr;
typedef struct GMatch GMatch;
typedef struct GStage GStage;
typedef struct GRow GRow;
typedef struct GOutput GOutput;
typedef struct GPath GPath;
typedef struct GGroup GGroup;
enum {GNUL,GINT,GREAL,GBOOL,GSTR,GNODE,GREL,GLIST,GMAP,GPATH,GTEMP,GSPAN,GDIST};
struct GV {
    int tag;
    union { int64 i; double d; char *s; GList *l; GEdge *e; GTemporal *t; GSpan *span; };
};
struct GList {
    int n,cap,hashed,mask;
    GV *v;
    char **names;
    int *index;
};
typedef struct GField {
    char *name;
    int att;
    Oid type;
    bool split;
} GField;
typedef struct GLabel {
    char *name,*filter;
    int n,*ids,filteratt,key;
    Bitmapset *columns;
} GLabel;
typedef struct GType {
    char *name,*field,*src,*dst;
    int kind,att;
} GType;
typedef struct GSymbol { char *name; int slot; } GSymbol;
typedef struct GPredValue {int64 vid;GV value;} GPredValue;
struct GExpr {
    int op,n,slot,elem;
    bool distinct,star;
    char *name,**keys;
    GV constant;
    GExpr **a;
    GMatch *sub;
    struct GProbe *probe;
    struct GHistogram *hist;
    GPredValue *truth;
    int cache_var,seen;
};
typedef struct GVertex {
    int slot,n;
    bool fresh;
    GLabel *label;
    char **keys;
    GExpr **vals;
    GExpr *seek[2],*anchors;
    char *text;
    int textatt;
    HTAB *eligible;
    int attempts;
    int64 *tested; /* signed VID encodes the outcome of a local test */
} GVertex;
typedef struct GRel {
    int slot,dir,lo,hi,n;
    bool payload;
    GExpr *predicate,*edge_test;
    GType **types;
} GRel;
struct GPath {
    GExpr *early;
    int nfilters;
    GExpr **node_filters; /* ALL(v IN nodes(path) WHERE ...) conjuncts */
    int bound;
    struct GSearch *cache;
    GVertex *v;
    GRel *r;
    int n,slot;
    bool shortest,all,reverse,length_only;
};
struct GMatch {
    int n,lo,hi;
    GPath *p;
    bool optional;
    GExpr *where;
    GExpr *unwind;
};
typedef struct GColumn {
    char *name;
    int slot,agg,share;
    bool late;
    GV *window;
    GExpr *expr;
} GColumn;
struct GStage {
    GExpr *leading;
    int nm,n,nout,nsort,limit,skip;
    bool distinct,aggregate,membership,late;
    GMatch **m;
    GExpr *where,**sort;
    GColumn *cols;
    int *dir;
};
struct GRow {
    MemoryContext arena;
    GV *v,*order;
    uint64 seq;
    GRow *next;
};
struct GOutput {
    GStage *stage;
    GOutput *sink;
    int unique_slot; /* one plus a proven unique input slot, zero if unknown */
    int n,cap,nbuckets,worst,ngroups;
    bool done,stream,multi;
    uint64 seq;
    GRow **rows;
    GGroup **buckets;
    MemoryContext ctx;
};
struct GQuery {
    GDatabase *db;
    ExpandSpec graph;
    struct GPLine *line;
    int orders;
    GInfo *info;
    int vertex_props,edge_props;
    bool writing;
    int nv,ns,np,nlabels,ntypes,nfields,at,offset; uint64 work;
    unsigned need[GX_SLOTS];
    GV env[GX_SLOTS],param[GX_SLOTS];
    GSymbol scope[GX_SLOTS];
    char *params[GX_SLOTS];
    GField fields[GX_SLOTS];
    GLabel labels[GX_SLOTS];
    GType types[GX_SLOTS];
    StringInfoData ops,choices;
    MemoryContext root,tmp,batch;
    struct GBatchEntry *cache;
    Size space,binding_bytes;
    uint64 paired_keys,truth_bytes;
    GOutput *out;
    /* Write results are flattened before leaving the writer snapshot. */
    HeapTuple *tuples;
    int ntuples;
    TupleDesc desc;
};
static GV gint(int64 v){return (GV){.tag=GINT,.i=v};}
static GV gnode(int64 v){return (GV){.tag=GNODE,.i=v};}
static GV gbool(bool v){return (GV){.tag=GBOOL,.i=v};}
static GV greal(double d){return (GV){.tag=GREAL,.d=d};}
static GV gtext(char *v){return (GV){.tag=GSTR,.s=v};}
static GV gnull(void){return (GV){0};}
static bool gx_true(GV v){gxneed(!v.tag || v.tag==GBOOL,"expected boolean");return v.tag && v.i;}
static bool gnum(GV v){return v.tag==GINT || v.tag==GREAL;}
static double gdbl(GV v){gxneed(gnum(v),"expected numeric");return v.tag==GINT?(double)v.i:v.d;}
static GV glist(int tag,int cap)
{
    GList *l=gxnew(GList,1);
    l->cap=Max(4,cap);
    l->v=gxnew(GV,l->cap);
    return (GV){.tag=tag,.l=l};
}
static void gappend(GList *l,GV v)
{
    if(l->n==l->cap){
        gxneed(l->cap<MaxAllocSize/(2*sizeof(GV)),"list too large");
        l->cap*=2;
        l->v=repalloc(l->v,l->cap*sizeof(GV));
    }
    l->v[l->n++]=v;
}
#include "gx_temporal.inc"
#include "gx_duration.inc"
static GV gcopy(GV v)
{
    if(v.tag==GSPAN){GSpan *s=gxnew(GSpan,1);*s=*v.span;v.span=s;}
    if(v.tag==GTEMP){GTemporal *t=gxnew(GTemporal,1);*t=*v.t;v.t=t;}
    if(v.tag==GSTR) v.s=pstrdup(v.s);
    if(v.tag==GREL){GEdge *e=gxnew(GEdge,1);*e=*v.e;v.e=e;}
    if(v.tag==GLIST || v.tag==GMAP || v.tag==GPATH){
        GV dest=glist(v.tag,v.l->n);
        if(v.tag==GMAP){
            dest.l->names=gxnew(char *,dest.l->cap);
            for(int i=0;i<v.l->n;i++) dest.l->names[i]=pstrdup(v.l->names[i]);
        }
        for(int i=0;i<v.l->n;i++) gappend(dest.l,gcopy(v.l->v[i]));
        return dest;
    }
    return v;
}
/* Convert only the integral part of a finite in-range float. Converting the
 * integer first silently aliases adjacent keys above 2^53. */
static int gxintfloat(int64 i,double d)
{
    int64 whole;
    if(isnan(d) || d>=0x1p63) return -1;
    if(d< -0x1p63) return 1;
    whole=(int64)d;
    if(i!=whole) return i>whole?1:-1;
    return ((double)whole>d)-((double)whole<d);
}
static int gcmp(GV a,GV b)
{
    if(!a.tag || !b.tag) return (!a.tag)-(!b.tag);
    if(a.tag!=b.tag){
        if(gnum(a) && gnum(b))
            return a.tag==GINT?gxintfloat(a.i,b.d):-gxintfloat(b.i,a.d);
        /* Cypher total order for grouping, sorting and min/max. */
        {
            static const int ranks[]={12,10,10,9,5,1,2,3,0,4,6,7,8};
            return ranks[a.tag]-ranks[b.tag];
        }
    }
    if(a.tag==GSPAN) return gs_cmp(a.span,b.span);
    if(a.tag==GTEMP) return gt_cmp(a.t,b.t);
    if(a.tag==GSTR) return strcmp(a.s,b.s);
    if(a.tag==GREAL){
        if(isnan(a.d) || isnan(b.d)) return (int)isnan(a.d)-(int)isnan(b.d);
        return (a.d>b.d)-(a.d<b.d);
    }
    if(a.tag==GREL) return (a.e->id>b.e->id)-(a.e->id<b.e->id);
    if(a.tag==GLIST || a.tag==GMAP || a.tag==GPATH){
        for(int i=0;i<Min(a.l->n,b.l->n);i++){
            int d=a.tag==GMAP?strcmp(a.l->names[i],b.l->names[i]):0;
            if(!d) d=gcmp(a.l->v[i],b.l->v[i]);
            if(d) return d;
        }
        return a.l->n-b.l->n;
    }
    return (a.i>b.i)-(a.i<b.i);
}
static uint32 ghash(GV v)
{
    if(v.tag==GSPAN) return hash_combine(v.span->months,hash_bytes_uint32((uint32)v.span->sec));
    if(v.tag==GTEMP) return hash_combine(v.t->jd,hash_bytes_uint32((uint32)v.t->ns));
    if(v.tag==GSTR) return hash_bytes((unsigned char *)v.s,strlen(v.s));
    if(v.tag==GREL) return hash_bytes_uint32((uint32)v.e->id);
    if(v.tag==GLIST || v.tag==GMAP || v.tag==GPATH){
        uint32 h=hash_bytes_uint32(v.l->n);
        check_stack_depth();
        for(int i=0;i<v.l->n;i++){
            if(v.tag==GMAP) h=hash_combine(h,ghash(gtext(v.l->names[i])));
            h=hash_combine(h,ghash(v.l->v[i]));
        }
        return h;
    }
    if(gnum(v)){
        double d=gdbl(v);
        if(d==0) d=0;
        if(isnan(d)) d=NAN;
        return hash_bytes((unsigned char *)&d,sizeof(d));
    }
    return hash_bytes_uint32((uint32)v.i);
}
static void gop(GQuery *q,const char *op)
{
    if(q->ops.len) appendStringInfoString(&q->ops," / ");
    appendStringInfoString(&q->ops,op);
}
static void gcheck(GQuery *q)
{
    if((++q->work&8191)==0){
        CHECK_FOR_INTERRUPTS();
        if(MemoryContextMemAllocated(q->root,true)>(Size)Max(work_mem,32768)*1024*12)
            ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("pgadj: statement memory guard exceeded")));
    }
}

static GV geval(GQuery *,GExpr *);
static GV gsubquery(GQuery *,GExpr *);
static void gfeed(GQuery *,GOutput *,int);
#include "gx_cache.inc"
#include "gx_estimate.inc"
#include "gx_values.inc"
#include "gx_catalog.inc"
#include "gx_bind.inc"
#include "gx_search.inc"
#include "gx_demand.inc"
#include "gx_entity.inc"
#include "gx_eval.inc"
#include "gx_batch.inc"
#include "gx_match.inc"
#include "gx_stage.inc"
#include "gx_result.inc"
#include "gx_write.inc"
