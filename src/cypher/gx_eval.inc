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
    if(v.tag==GDATE){
        int y,m,d;
        int64 day=v.i/86400000-(v.i%86400000<0);
        gxneed(day>=-UNIX_EPOCH_JDATE && day<INT_MAX-UNIX_EPOCH_JDATE,"datetime out of range");
        j2date((int)day+UNIX_EPOCH_JDATE,&y,&m,&d);
        if(gxstr(key,"month")) return gint(m);
        if(gxstr(key,"day")) return gint(d);
        if(gxstr(key,"year")) return gint(y);
    }
    if(v.tag==GREL){
        for(int i=0;i<q->ntypes;i++){
            GType *t=q->types+i;
            if(t->kind==v.e->kind && gxstr(t->field,key) && t->att){
                gxneed(v.e->loaded,"edge projection missing");
                return v.e->null?gnull():gint(v.e->value);
            }
        }
        return gnull();
    }
    if(v.tag==GNODE){
        GField *f=gfield(q,key);
        bool z;
        Datum data;
        char *s;
        if(!f) return gnull();
        data=gx_attr(q->db,v.i,f->att,f->type,&z);
        if(z) return gnull();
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
static GV gequal(GV a,GV b)
{
    bool unknown=false;
    check_stack_depth();
    if(!a.tag || !b.tag) return gnull();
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
static GV gbinary(char *op,GV a,GV b)
{
    int cmp;
    if(b.tag==GLIST && !b.l->n && gxstr(op,"IN")) return gbool(false);
    if(!a.tag || !b.tag) return gnull();
    if(gxstr(op,"XOR")) return gbool(gx_true(a)!=gx_true(b));
    if(gxstr(op,"IN")){
        gxneed(b.tag==GLIST,"IN requires a list");
        if(a.tag==GMAP || a.tag==GLIST){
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
    if(gxstr(op,"/")){gxneed(gdbl(b)!=0,"division by zero");return greal(gdbl(a)/gdbl(b));}
    invalid("pgadj: unsupported operator %s",op);
    return gnull();
}
static GV gcall(GQuery *q,GExpr *e)
{
    char *fn=e->name;
    GV v;
    if(gxstr(fn,"coalesce")){
        for(int j=0;j<e->n;j++){
            v=geval(q,e->a[j]);
            if(v.tag) return v;
        }
        return gnull();
    }
    gxneed(e->n==1,"invalid call to %s",fn);
    v=geval(q,e->a[0]);
    if(!v.tag) return v;
    if(gxstr(fn,"tointeger")){
        if(v.tag==GINT) return v;
        if(v.tag==GSTR) return gint(pg_strtoint64(v.s));
        gxneed(v.tag==GREAL && v.d>=-0x1p63 && v.d<0x1p63,"invalid integer conversion");
        return gint((int64)v.d);
    }
    if(gxstr(fn,"tofloat")) return greal(gdbl(v));
    if(gxstr(fn,"floor")) return greal(floor(gdbl(v)));
    if(gxstr(fn,"datetime")){
        v=gprop(q,v,"epochMillis");if(!v.tag) return v;
        gxneed(v.tag==GINT,"expected epochMillis");v.tag=GDATE;return v;
    }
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
        case X_OP:
            a=geval(q,e->a[0]);b=geval(q,e->a[1]);return gbinary(e->name,a,b);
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
