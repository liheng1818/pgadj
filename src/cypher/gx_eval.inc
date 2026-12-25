#include "catalog/pg_collation_d.h"
#include "utils/datetime.h"
/* Membership caches live with their list, never in the per-row context.
 * Distinct collection and IN use identical value equality. */
static bool gcontains(GList *l,GV a)
{
    uint32 h;
    if(l->n<32){
        for(int i=0;i<l->n;i++) if(!gcmp(a,l->v[i])) return true;
        return false;
    }
    if(l->mask<2*l->n){
        int n=128;
        while(n<=2*l->n) n*=2;
        if(l->index) pfree(l->index);
        l->index=MemoryContextAllocZero(GetMemoryChunkContext(l),sizeof(int)*n);
        l->mask=n-1;
        l->hashed=0;
    }
    while(l->hashed<l->n){
        int pos=l->hashed++;
        GV v=l->v[pos];
        h=ghash(v)&l->mask;
        while(l->index[h] && gcmp(v,l->v[l->index[h]-1])) h=(h+1)&l->mask;
        l->index[h]=pos+1;
    }
    h=ghash(a)&l->mask;
    while(l->index[h]){
        if(!gcmp(a,l->v[l->index[h]-1])) return true;
        h=(h+1)&l->mask;
    }
    return false;
}
static GV gprop(GQuery *q,GV v,char *key)
{
    if(!v.tag) return v;
    if(v.tag==GMAP){
        for(int i=0;i<v.l->n;i++) if(gxstr(key,v.l->names[i])) return v.l->v[i];
        return gnull();
    }
    if(v.tag==GSPAN){
        if(gxstr(key,"months")) return gint(v.span->months);
        if(gxstr(key,"days")) return gint(v.span->days);
        if(gxstr(key,"seconds")) return gint(v.span->sec);
        if(gxstr(key,"nanosecondsOfSecond")) return gint(v.span->nano);
    }
    if(v.tag==GTEMP) return gt_prop(v.t,key);
    if(v.tag==GREL){
        for(int i=0;i<q->ntypes;i++){
            GType *t=q->types+i;
            if(t->kind==v.e->kind && gxstr(t->field,key) && t->att){
                if(!v.e->loaded){
                    GEdge edge;
                    GArcCursor *c=gx_cursor_open(q->db,v.e->src,v.e->kind,0,t->att,v.e->dst);
                    while(gx_cursor_next(c,&edge) && edge.dst==v.e->dst){
                        if(edge.id!=v.e->id) continue;
                        *v.e=edge;
                        break;
                    }
                    gx_cursor_close(c);
                    gxneed(v.e->loaded,"edge projection missing");
                }
                return v.e->null?gnull():gint(v.e->value);
            }
        }
        return q->edge_props?gprop(q,ge_extra(q,v),key):gnull();
    }
    if(v.tag==GNODE){
        GField *f=gfield(q,key);
        bool z;
        Datum data;
        char *s;
        if(!f) return q->vertex_props?gprop(q,ge_extra(q,v),key):gnull();
        data=gx_attr(q->db,v.i,f->att,f->type,&z);
        if(z) return gnull();
        if(f->type==FLOAT8OID) return greal(DatumGetFloat8(data));
        if(f->type==INT8OID) return gint(DatumGetInt64(data));
        if(f->type==INT4OID) return gint(DatumGetInt32(data));
        if(f->type==BOOLOID) return gbool(DatumGetBool(data));
        s=TextDatumGetCString(data);
        if(f->split){
            GV list=glist(GLIST,2);
            if(*s){
                char *v_;
                while((v_=strsep(&s,";"))!=NULL) gappend(list.l,gtext(v_));
            }
            return list;
        }
        return gtext(s);
    }
    invalid("pgadj: invalid property access %s",key);
    return gnull();
}
/* Grouping treats nulls as equal. Predicate equality propagates unknown
 * unless a different key, length or element proves inequality. */
static bool gnotnumber(GV a){return a.tag==GREAL && isnan(a.d);}
static GV gequal(GV a,GV b)
{
    bool unknown=false;
    check_stack_depth();
    if(!a.tag || !b.tag) return gnull();
    if(gnotnumber(a) || gnotnumber(b)) return gbool(false);
    if(a.tag!=b.tag || (a.tag!=GMAP && a.tag!=GLIST)) return gbool(!gcmp(a,b));
    if(a.l->n!=b.l->n) return gbool(false);
    for(int i=0;i<a.l->n;i++){
        GV v;
        if(a.tag==GMAP && !gxstr(a.l->names[i],b.l->names[i])) return gbool(false);
        v=gequal(a.l->v[i],b.l->v[i]);
        if(!v.tag) unknown=true;
        else if(!v.i) return gbool(false);
    }
    return unknown?gnull():gbool(true);
}
static GV gstring_value(GV x)
{
    switch(x.tag){
        case GSPAN:return gtext(gs_format(x.span));
        case GTEMP:return gtext(gt_format(x.t));
        case GSTR:case GNUL:return x;
        case GBOOL:return gtext(x.i?"true":"false");
        case GINT:return gtext(psprintf(INT64_FORMAT,x.i));
        case GREAL:{
            char *s=DatumGetCString(DirectFunctionCall1(float8out,Float8GetDatum(x.d)));
            if(isfinite(x.d) && !strpbrk(s,".eE")) s=psprintf("%s.0",s);
            return gtext(s);
        }
        default:invalid("pgadj: cannot convert value to text");
    }
    return gnull();
}
static GV gbinary(char *op,GV a,GV b)
{
    int cmp;
    if(b.tag==GLIST && !b.l->n && gxstr(op,"IN")) return gbool(false);
    if(!a.tag || !b.tag) return gnull();
    if(gxstr(op,"+") && (a.tag==GLIST || b.tag==GLIST)){
        GV list=glist(GLIST,8);
        for(int j=0;j<2;j++){
            GV x=j?b:a;
            if(x.tag==GLIST){
                for(int k=0;k<x.l->n;k++) gappend(list.l,x.l->v[k]);
            }else gappend(list.l,x);
        }
        return list;
    }
    if(gxstr(op,"+") && (a.tag==GSTR || b.tag==GSTR))
        return gtext(psprintf("%s%s",gstring_value(a).s,gstring_value(b).s));
    if(gxstr(op,"XOR")) return gbool(gx_true(a)!=gx_true(b));
    if(gxstr(op,"IN")){
        gxneed(b.tag==GLIST,"IN requires a list");
        if(a.tag==GMAP || a.tag==GLIST || gnotnumber(a)){
            bool unknown=false;
            for(int i=0;i<b.l->n;i++){
                GV v=gequal(a,b.l->v[i]);
                if(!v.tag) unknown=true;
                else if(v.i) return v;
            }
            return unknown?gnull():gbool(false);
        }
        if(gcontains(b.l,a)) return gbool(true);
        return gcontains(b.l,gnull())?gnull():gbool(false);
    }
    if(a.tag==GMAP || a.tag==GLIST){
        if(gxstr(op,"=")) return gequal(a,b);
        if(gxstr(op,"<>")){
            GV v=gequal(a,b);
            return v.tag?gbool(!v.i):v;
        }
    }
    /* Predicate order is partial. The grouping/sort comparator must
     * remain total and must not be used to order incomparable values. */
    if(gxstr(op,"=") || gxstr(op,"<>")){
        if(gnotnumber(a) || gnotnumber(b)) return gbool(*op!='=');
    }else if(*op=='<' || *op=='>'){
        if(a.tag!=b.tag && !(gnum(a) && gnum(b))) return gnull();
        if(gnotnumber(a) || gnotnumber(b)) return gbool(false);
        if(a.tag==GLIST){
            check_stack_depth();
            for(int i=0;i<Min(a.l->n,b.l->n);i++){
                GV x=a.l->v[i],y=b.l->v[i],same=gequal(x,y);
                if(!same.tag || !same.i) return gbinary(op,x,y);
            }
        }
    }
    cmp=gcmp(a,b);
    if(gxstr(op,"=")) return gbool(cmp==0);
    if(gxstr(op,"<>")) return gbool(cmp!=0);
    if(gxstr(op,"<")) return gbool(cmp<0);
    if(gxstr(op,">")) return gbool(cmp>0);
    if(gxstr(op,"<=")) return gbool(cmp<=0);
    if(gxstr(op,">=")) return gbool(cmp>=0);
    gxneed(gnum(a) && gnum(b),"numeric expression required");
    if(a.tag==GINT && b.tag==GINT){
        int64 z;
        if(gxstr(op,"+")){gxneed(!pg_add_s64_overflow(a.i,b.i,&z),"integer overflow");return gint(z);}
        if(gxstr(op,"-")){gxneed(!pg_sub_s64_overflow(a.i,b.i,&z),"integer overflow");return gint(z);}
        if(gxstr(op,"*")){gxneed(!pg_mul_s64_overflow(a.i,b.i,&z),"integer overflow");return gint(z);}
        if(gxstr(op,"%") || gxstr(op,"/")){
            gxneed(b.i && !(b.i==-1 && a.i==PG_INT64_MIN),"invalid division");
            return gint(*op=='%'?a.i%b.i:a.i/b.i);
        }
    }
    if(gxstr(op,"+")) return greal(gdbl(a)+gdbl(b));
    if(gxstr(op,"-")) return greal(gdbl(a)-gdbl(b));
    if(gxstr(op,"*")) return greal(gdbl(a)*gdbl(b));
    if(gxstr(op,"^")) return greal(pow(gdbl(a),gdbl(b)));
    if(gxstr(op,"%")) return greal(fmod(gdbl(a),gdbl(b)));
    if(gxstr(op,"/")){
        double x=gdbl(a),y=gdbl(b);
        if(y==0.) return greal(x==0.?NAN:copysign(INFINITY,signbit(y)?-x:x));
        return greal(x/y);
    }
    invalid("pgadj: unsupported operator %s",op);
    return gnull();
}
static GV gcall(GQuery *q,GExpr *e)
{
    char *fn=e->name;
    GV v;
    int kind=gt_kind(fn);
    if(gxstr(fn,"duration")) return gs_build(geval(q,e->a[0]));
    if(gxstr(fn,"between") || gxstr(fn,"inmonths") || gxstr(fn,"indays") || gxstr(fn,"inseconds")){
        GV left=geval(q,e->a[0]),right=geval(q,e->a[1]);
        return gs_between(fn,left,right);
    }
    if(gxstr(fn,"rand")) return greal(pg_prng_double(&pg_global_prng_state));
    if(gxstr(fn,"fromepoch") || gxstr(fn,"fromepochmillis")){
        GV epoch=geval(q,e->a[0]),frac=e->n==2?geval(q,e->a[1]):gint(0);
        if(!epoch.tag || !frac.tag) return gnull();
        gxneed(epoch.tag==GINT && frac.tag==GINT && frac.i>=0 && frac.i<GT_SEC,"invalid epoch");
        if(e->n==1) return gt_epoch(epoch.i/1000,(epoch.i%1000)*1000000);
        return gt_epoch(epoch.i,frac.i);
    }
    if((kind && !e->n) || gxstr(fn,"transaction") || gxstr(fn,"statement") || gxstr(fn,"realtime")){
        GV zone=e->n?geval(q,e->a[0]):gtext("Z");
        if(!zone.tag) return gnull();
        gxneed(zone.tag==GSTR,"expected timezone");
        return gt_now(kind?kind:e->elem,fn,zone.s);
    }
    if(kind) return gt_new(kind,geval(q,e->a[0]),NULL,gnull());
    if(gxstr(fn,"truncate")){
        GV unit=geval(q,e->a[0]),input=geval(q,e->a[1]);
        GV extra=e->n==3?geval(q,e->a[2]):gnull();
        if(!unit.tag || !input.tag || (e->n==3 && !extra.tag)) return gnull();
        gxneed(unit.tag==GSTR,"expected truncation unit");
        return gt_new(e->elem,input,unit.s,extra);
    }
    if(gxstr(fn,"split") || gxstr(fn,"substring")){
        GV textval=geval(q,e->a[0]),arg=geval(q,e->a[1]);
        GV len=e->n==3?geval(q,e->a[2]):gnull();
        if(!textval.tag || !arg.tag || (e->n==3 && !len.tag)) return gnull();
        gxneed(textval.tag==GSTR,"expected string");
        if(gxstr(fn,"split")){
            char *s=textval.s,*next;
            GV list=glist(GLIST,4);
            gxneed(arg.tag==GSTR && *arg.s,"expected a non-empty delimiter");
            while((next=strstr(s,arg.s))!=NULL){
                gappend(list.l,gtext(pnstrdup(s,next-s)));
                s=next+strlen(arg.s);
            }
            gappend(list.l,gtext(pstrdup(s)));
            return list;
        }
        gxneed(arg.tag==GINT && arg.i>=0 && arg.i<PG_INT32_MAX &&
               (!len.tag || (len.tag==GINT && len.i>=0 && len.i<=PG_INT32_MAX)),"invalid substring bounds");
        return gtext(TextDatumGetCString(len.tag?
             DirectFunctionCall3(text_substr,CStringGetTextDatum(textval.s),Int32GetDatum(arg.i+1),Int32GetDatum(len.i)):
             DirectFunctionCall2(text_substr_no_len,CStringGetTextDatum(textval.s),Int32GetDatum(arg.i+1))));
    }
    if(gxstr(fn,"coalesce")){
        for(int j=0;j<e->n;j++){
            v=geval(q,e->a[j]);
            if(v.tag) return v;
        }
        return gnull();
    }
    if(gxstr(fn,"range")){
        GV a=geval(q,e->a[0]),b=geval(q,e->a[1]),step=e->n==3?geval(q,e->a[2]):gint(1);
        int64 cur;
        if(!a.tag || !b.tag || !step.tag) return gnull();
        gxneed(a.tag==GINT && b.tag==GINT && step.tag==GINT && step.i!=0,"invalid range");
        v=glist(GLIST,8);
        cur=a.i;
        while(step.i>0?cur<=b.i:cur>=b.i){
            gcheck(q);
            gappend(v.l,gint(cur));
            if(pg_add_s64_overflow(cur,step.i,&cur)) break;
        }
        return v;
    }
    gxneed(e->n==1,"invalid call to %s",fn);
    v=geval(q,e->a[0]);
    if(!v.tag) return v;
    if(gxstr(fn,"id") && (v.tag==GNODE || v.tag==GREL))
        return gint(v.tag==GNODE?v.i:v.e->id);
    if(gxstr(fn,"labels")) return ge_labels(q,v);
    if(gxstr(fn,"properties")) return ge_properties(q,v);
    if(gxstr(fn,"keys")){
        GV map=ge_properties(q,v),keys=glist(GLIST,map.l->n);
        for(int i=0;i<map.l->n;i++) gappend(keys.l,gtext(map.l->names[i]));
        return keys;
    }
    if(gxstr(fn,"tointeger")){
        if(v.tag==GINT) return v;
        if(v.tag==GSTR){
            char *end;
            long double n;
            errno=0;
            n=strtold(v.s,&end);
            if(errno || end==v.s || !isfinite(n) || n< -0x1p63L || n>=0x1p63L) return gnull();
            while(*end && isspace((unsigned char)*end)) end++;
            return *end?gnull():gint((int64)n);
        }
        gxneed(v.tag==GREAL && v.d>=-0x1p63 && v.d<0x1p63,"invalid integer conversion");
        return gint((int64)v.d);
    }
    if(gxstr(fn,"tostring")) return gstring_value(v);
    if(gxstr(fn,"toupper") || gxstr(fn,"tolower") || gxstr(fn,"trim")){
        Datum d;
        gxneed(v.tag==GSTR,"expected string");
        d=CStringGetTextDatum(v.s);
        if(gxstr(fn,"trim")) return gtext(TextDatumGetCString(DirectFunctionCall1(btrim1,d)));
        return gtext(TextDatumGetCString(DirectFunctionCall1Coll(gxstr(fn,"toupper")?upper:lower,
                                            DEFAULT_COLLATION_OID,d)));
    }
    if(gxstr(fn,"abs")){
        if(v.tag==GINT){gxneed(v.i!=PG_INT64_MIN,"integer overflow");return gint(v.i<0?-v.i:v.i);}
        return greal(fabs(gdbl(v)));
    }
    if(gxstr(fn,"sign")) return gint((gdbl(v)>0)-(gdbl(v)<0));
    if(gxstr(fn,"sqrt")) return greal(sqrt(gdbl(v)));
    if(gxstr(fn,"ceil")) return greal(ceil(gdbl(v)));
    if(gxstr(fn,"round")) return greal(floor(gdbl(v)+0.5));
    if(gxstr(fn,"toboolean")){
        if(v.tag==GBOOL) return v;
        gxneed(v.tag==GSTR,"expected boolean or string");
        if(!pg_strcasecmp(v.s,"true")) return gbool(true);
        if(!pg_strcasecmp(v.s,"false")) return gbool(false);
        return gnull();
    }
    if(gxstr(fn,"tofloat")){
        if(v.tag==GSTR){
            char *end;
            double n;
            errno=0;
            n=strtod(v.s,&end);
            if(errno || end==v.s) return gnull();
            while(*end && isspace((unsigned char)*end)) end++;
            return *end?gnull():greal(n);
        }
        return greal(gdbl(v));
    }
    if(gxstr(fn,"floor")) return greal(floor(gdbl(v)));
    if(v.tag==GLIST && gxstr(fn,"last")) return v.l->n?v.l->v[v.l->n-1]:gnull();
    if(v.tag==GLIST && (gxstr(fn,"tail") || gxstr(fn,"reverse"))){
        GV result=glist(GLIST,v.l->n);
        bool rev=gxstr(fn,"reverse");
        for(int k=rev?0:1;k<v.l->n;k++) gappend(result.l,v.l->v[rev?v.l->n-k-1:k]);
        return result;
    }
    if(v.tag==GSTR && gxstr(fn,"reverse"))
        return gtext(TextDatumGetCString(DirectFunctionCall1(text_reverse,CStringGetTextDatum(v.s))));
    if(v.tag==GLIST && gxstr(fn,"head")) return v.l->n?v.l->v[0]:gnull();
    if(v.tag==GSTR && gxstr(fn,"size")) return gint(pg_mbstrlen(v.s));
    if(v.tag==GREL && gxstr(fn,"type")){
        for(int i=0;i<q->ntypes;i++) if(q->types[i].kind==v.e->kind) return gtext(q->types[i].name);
        invalid("pgadj: unmapped relationship type");
    }
    if(v.tag==GLIST && gxstr(fn,"size")) return gint(v.l->n);
    if(v.tag==GDIST && gxstr(fn,"length")) return gint(v.i);
    if(v.tag==GPATH){
        if(gxstr(fn,"nodes")) return v.l->v[0];
        if(gxstr(fn,"relationships")) return v.l->v[1];
        if(gxstr(fn,"length")) return gint(v.l->v[1].l->n);
    }
    if(v.tag==GREL){
        if(gxstr(fn,"startnode")) return gnode(v.e->src);
        if(gxstr(fn,"endnode")) return gnode(v.e->dst);
    }
    invalid("pgadj: unsupported function or input type for %s",fn);
    return gnull();
}
static GV geval(GQuery *q,GExpr *e)
{
    GV a,b;
    if(!e) return gnull();
    check_stack_depth();
    switch(e->op){
        case X_CONST:return e->constant;
        case X_VAR:return q->env[e->slot];
        case X_QUANT:{
            bool unknown=false;
            int matches=0;
            a=geval(q,e->a[0]);if(!a.tag) return a;
            gxneed(a.tag==GLIST,"predicate requires a list");
            for(int j=0;j<a.l->n;j++){
                q->env[e->slot]=a.l->v[j];
                b=geval(q,e->a[1]);
                if(!b.tag){unknown=true;continue;}
                if(gx_true(b)){
                    if(e->elem==CPFK_ANY) return gbool(true);
                    if(e->elem==CPFK_NONE) return gbool(false);
                    if(e->elem==CPFK_SINGLE && ++matches>1) return gbool(false);
                }else if(e->elem==CPFK_ALL) return gbool(false);
            }
            if(unknown) return gnull();
            return gbool(e->elem==CPFK_ALL || e->elem==CPFK_NONE ||
                         (e->elem==CPFK_SINGLE && matches==1));
        }
        case X_SLICE:{
            GV lo,hi;
            int64 l,h;
            a=geval(q,e->a[0]);if(!a.tag) return a;
            gxneed(a.tag==GLIST,"slice requires a list");
            lo=e->a[2]?geval(q,e->a[2]):gint(0);
            hi=e->a[1]?geval(q,e->a[1]):gint(a.l->n);
            if(!lo.tag || !hi.tag) return gnull();
            gxneed(lo.tag==GINT && hi.tag==GINT,"expected integer slice limits");
            l=Max(0,lo.i<0?lo.i+a.l->n:lo.i);
            h=Min(a.l->n,hi.i<0?hi.i+a.l->n:hi.i);
            b=glist(GLIST,8);
            for(;l<h;l++) gappend(b.l,a.l->v[l]);
            return b;
        }
        case X_ELEMENT:{
            int64 k;
            a=geval(q,e->a[0]);b=geval(q,e->a[1]);
            if(!a.tag || !b.tag) return gnull();
            if(b.tag==GSTR) return gprop(q,a,b.s);
            gxneed(a.tag==GLIST && b.tag==GINT,"expected integer list subscript");
            k=b.i<0?b.i+a.l->n:b.i;
            return k<0 || k>=a.l->n?gnull():a.l->v[k];
        }
        case X_STRING:{
            Size n,m;
            a=geval(q,e->a[0]);b=geval(q,e->a[1]);
            if(a.tag!=GSTR || b.tag!=GSTR) return gnull();
            n=strlen(a.s);m=strlen(b.s);
            if(n<m) return gbool(false);
            if(e->slot==CSMO_CONTAINS) return gbool(strstr(a.s,b.s)!=NULL);
            return gbool(!memcmp(a.s+(e->slot==CSMO_ENDS_WITH?n-m:0),b.s,m));
        }
        case X_PROP:return gprop(q,geval(q,e->a[0]),e->name);
        case X_CALL:return gcall(q,e);
        case X_OP:{
            GPredValue *slot=NULL;
            GV result;
            int64 vid=0;
            if(e->cache_var && q->env[e->cache_var-1].tag==GNODE){
                vid=q->env[e->cache_var-1].i;
                if(!e->truth && ++e->seen==16 && q->truth_bytes+1024*sizeof(*slot)<=(Size)work_mem*64){
                    e->truth=MemoryContextAllocZero(q->batch,1024*sizeof(*slot));
                    if(!q->truth_bytes) gop(q,"NodePredicateCache");
                    q->truth_bytes+=1024*sizeof(*slot);
                }
                if(e->truth){
                    slot=e->truth+((uint64)vid%1024);
                    if(slot->vid==vid){q->info->predicate_hits++;return slot->value;}
                    q->info->predicate_misses++;
                }
            }
            a=geval(q,e->a[0]);b=geval(q,e->a[1]);result=gbinary(e->name,a,b);
            if(slot) *slot=(GPredValue){vid,result};
            return result;
        }
        case X_NULL:return gbool((geval(q,e->a[0]).tag!=0)==(e->slot!=0));
        case X_NOT:
            a=geval(q,e->a[0]);return a.tag?gbool(!gx_true(a)):a;
        case X_OR:case X_AND:{
            bool z=false,any=e->op==X_OR;
            for(int i=0;i<e->n;i++){
                a=geval(q,e->a[i]);
                if(!a.tag) z=true;else if(gx_true(a)==any) return gbool(any);
            }
            return z?gnull():gbool(!any);
        }
        case X_CASE:
            a=geval(q,e->a[0]);
            for(int i=1;i<e->n-1;i+=2){
                b=geval(q,e->a[i]);
                if(e->a[0]?gx_true(gequal(a,b)):gx_true(b)) return geval(q,e->a[i+1]);
            }
            return geval(q,e->a[e->n-1]);
        case X_LIST:case X_MAP:
            a=glist(e->op==X_LIST?GLIST:GMAP,e->n);
            a.l->names=e->keys;
            for(int i=0;i<e->n;i++) gappend(a.l,geval(q,e->a[i]));
            return a;
        case X_EXISTS:case X_PATTERN:return gsubquery(q,e);
        case X_COMP:
            a=geval(q,e->a[0]);if(!a.tag) return a;
            gxneed(a.tag==GLIST,"comprehension expects list");
            b=glist(GLIST,a.l->n);
            for(int i=0;i<a.l->n;i++){
                q->env[e->slot]=a.l->v[i];
                if(!e->a[1] || gx_true(geval(q,e->a[1])))
                    gappend(b.l,e->a[2]?geval(q,e->a[2]):a.l->v[i]);
            }
            return b;
        case X_REDUCE:
            a=geval(q,e->a[0]);b=geval(q,e->a[1]);if(!b.tag) return b;
            gxneed(b.tag==GLIST,"reduce expects list");
            for(int i=0;i<b.l->n;i++){
                q->env[e->slot]=a;q->env[e->elem]=b.l->v[i];a=geval(q,e->a[2]);
            }
            return a;
    }
    invalid("pgadj: invalid expression");
    return gnull();
}
