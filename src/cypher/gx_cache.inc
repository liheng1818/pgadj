/* Backend-local immutable syntax. Never cache a model pointer, Param,
 * MVCC value, tuplestore, or executable GQuery. A callback pins a cache
 * line until its user context is reset, including ERROR cleanup. */
#include "utils/inval.h"
#include "miscadmin.h"
#define GP_ARMS 8
typedef struct GPOrder {
    int n,seq[GP_ARMS];
    double card[GP_ARMS][3];
    int signature[GP_ARMS][6];
    uint64 epoch;
    ExpandSpec graph;
} GPOrder;
typedef struct GPLine {
    MemoryContext ctx;
    List *tree;
    char *text;
    Oid role;
    int pins;
    GPOrder plans[4];
} GPLine;
static GPLine gp_lines[32];
static uint64 gp_epoch=1;

static void
gp_invalidated(Datum arg,Oid relid)
{
    gp_epoch++;
}
static void gp_release(void *data){((GPLine *)data)->pins--;}
static List *
gp_parse(const char *text,GQuery *q)
{
    unsigned len=strlen(text);
    GPLine *line=gp_lines+hash_bytes((const unsigned char *)text,len)%lengthof(gp_lines);
    MemoryContextCallback *pin;
    static bool installed=false;
    if(!pgadj_plan_cache || len>16384) return parse_cypher(text);
    if(!installed){CacheRegisterRelcacheCallback(gp_invalidated,(Datum)0);installed=true;}
    if(!line->ctx || line->role!=GetUserId() || !gxstr(line->text,text)){
        MemoryContext tmp,old;
        List *tree;
        char *key;
        if(line->pins) return parse_cypher(text);
        tmp=AllocSetContextCreate(CurrentMemoryContext,"pgadj syntax",ALLOCSET_SMALL_SIZES);
        old=MemoryContextSwitchTo(tmp);
        key=pstrdup(text);
        tree=parse_cypher(key);
        MemoryContextSwitchTo(old);
        if(MemoryContextMemAllocated(tmp,true)>256*1024) return tree;
        if(line->ctx) MemoryContextDelete(line->ctx);
        MemoryContextSetParent(tmp,CacheMemoryContext);
        *line=(GPLine){.ctx=tmp,.tree=tree,.role=GetUserId(),.text=key};
    }else if(q) q->info->syntax_hits++;
    pin=palloc(sizeof(*pin));
    pin->func=gp_release;pin->arg=line;
    MemoryContextRegisterResetCallback(CurrentMemoryContext,pin);
    line->pins++;
    if(q) q->line=line;
    return line->tree;
}
