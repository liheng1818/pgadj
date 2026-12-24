#include "postgres.h"
#include "fmgr.h"
#include "utils/builtins.h"
#include "nodes/cypher_nodes.h"
#include "parser/cypher_parser.h"
#define need(x) do { if(!(x)) ereport(ERROR,(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),errmsg("outside pgadj read subset: %s",#x))); } while(0)
#define eq(x,y) ((x)&&(y)&&strcmp((x),(y))==0)
typedef struct {bool author,reply,distinct; const char *extra,*src,*dst; int hops; int direction,limit; const char *fields[8],*sort[8];int n,k;} GraphIR;
static char *single(List *l){
 need(list_length(l)==1&&IsA(linitial(l),String));return strVal(linitial(l));
}
static char *var(Node *x){need(x&&IsA(x,ColumnRef));return single(((ColumnRef*)x)->fields);}
static const char *property(Node *x,cypher_node *b,cypher_relationship *e){
 need(x&&IsA(x,A_Indirection));
 A_Indirection *a=(void*)x;
 char *v=var(a->arg),*p=single(a->indirection);
 if(eq(v,e->name)){
  need(((eq(e->label,"KNOWS")||eq(e->label,"LIKES"))&&eq(p,"creationDate"))||
       (eq(e->label,"HAS_MEMBER")&&eq(p,"joinDate"))||
       (eq(e->label,"WORK_AT")&&eq(p,"workFrom"))||
       (eq(e->label,"STUDY_AT")&&eq(p,"classYear")));
  return "h.ts";
 }
 need(eq(v,b->name));
 if(eq(p,"id"))return "f.id";
 need(eq(b->label,"Person"));
 if(eq(p,"firstName"))return "f.fn";
 if(eq(p,"lastName"))return "f.ln";
 elog(ERROR,"unknown property");return NULL;
}
static int number(Node *n){
 need(n&&IsA(n,A_Const)&&!((A_Const*)n)->isnull&&IsA(&((A_Const*)n)->val,Integer));
 return intVal(&((A_Const*)n)->val);
}
static const char *sf_table(const char *label){
 static const char *labels[]={"Person","Message","Post","Comment","Forum","Place","Organisation","Tag","TagClass"};
 static const char *tables[]={"public.p","public.m","public.post","public.comment64","public.forum","public.place","public.org","public.tag","public.tc"};
 for(int i=0;i<lengthof(labels);i++)if(eq(label,labels[i]))return tables[i];
 elog(ERROR,"unsupported SF1 label");return NULL;
}
static GraphIR bind_graph(List *l){
 GraphIR g={.limit=-1};
 need(list_length(l)==3&&!llast(l)&&is_ag_node(linitial(l),cypher_match)&&is_ag_node(lsecond(l),cypher_return));
 cypher_match *m=linitial(l);cypher_return *r=lsecond(l);
 need(!m->optional&&list_length(m->pattern)==1&&!r->skip&&!r->larg&&!r->rarg);
 cypher_path *p=linitial(m->pattern);
 need(is_ag_node(p,cypher_path)&&!p->var_name&&list_length(p->path)==3);
 cypher_node *a=linitial(p->path),*b=llast(p->path);cypher_relationship *e=lsecond(p->path);
 need(is_ag_node(a,cypher_node)&&is_ag_node(e,cypher_relationship)&&is_ag_node(b,cypher_node));
 need(a->name&&b->name&&!eq(a->name,b->name)&&!eq(e->name,a->name)&&!eq(e->name,b->name));
 need(e->label&&a->label&&b->label);
 g.src=a->label;g.dst=b->label;
 if(!eq(e->label,"KNOWS") && !(eq(e->label,"HAS_CREATOR")&&eq(g.src,"Message")&&eq(g.dst,"Person")&&e->dir==1)
     && !(eq(e->label,"REPLY_OF")&&eq(g.src,"Message")&&eq(g.dst,"Message")&&e->varlen)){
  sf_table(g.src);sf_table(g.dst);
  need(!e->varlen||eq(g.src,g.dst));
  g.extra=e->label;
 }
 g.reply=eq(a->label,"Message")&&eq(b->label,"Message")&&eq(e->label,"REPLY_OF")&&e->varlen;
 need((g.extra||g.reply||eq(b->label,"Person"))&&!b->props&&!e->props&&is_ag_node(a->props,cypher_map));
 List *kv=((cypher_map*)a->props)->keyvals;
 need(list_length(kv)==2&&IsA(linitial(kv),String)&&eq(strVal(linitial(kv)),"id")&&is_ag_node(lsecond(kv),cypher_param)&&eq(((cypher_param*)lsecond(kv))->name,"id"));
 g.author=eq(a->label,"Message")&&eq(e->label,"HAS_CREATOR")&&e->dir==1;
 need(g.extra||g.reply||g.author||(eq(a->label,"Person")&&eq(e->label,"KNOWS")));
 g.direction=e->dir;g.distinct=r->distinct;
 if(e->varlen){
  need(!eq(g.src,"Comment")||!eq(e->label,"REPLY_OF"));
  need(!g.author&&!e->name&&g.distinct&&IsA(e->varlen,A_Indices));
  A_Indices *z=(void*)e->varlen;
  need(number(z->lidx)==1);g.hops=number(z->uidx);need(g.hops>=1&&g.hops<=32);
  need(is_ag_node(m->where,cypher_comparison_aexpr));
  cypher_comparison_aexpr *w=(void*)m->where;
  need(eq(single(w->name),"<>")&&eq(var(w->lexpr),a->name)&&eq(var(w->rexpr),b->name));

 }else need(!m->where);
 ListCell *lc;
 foreach(lc,r->items){
  ResTarget *t=lfirst(lc);need(IsA(t,ResTarget)&&!t->name&&g.n<8);
  g.fields[g.n++]=property(t->val,b,e);
 }
 need(g.n);
 foreach(lc,r->order_by){
  SortBy *t=lfirst(lc);need(IsA(t,SortBy)&&g.k<8);
  g.sort[g.k++]=psprintf("%s %s",property(t->node,b,e),t->sortby_dir==SORTBY_DESC?"desc":"asc");
 }
 if(r->limit){g.limit=number(r->limit);need(g.limit>=0);}
 return g;
}
static char *lower_graph(GraphIR g,bool native){
 StringInfoData s;initStringInfo(&s);
 const char *root=sf_table(g.src);
 const char *dest=sf_table(g.dst);
 const char *kind=g.reply?"3":g.author?"2":"1";
 if(g.extra){
  need(native);
  kind=psprintf("(select public.pgadj_resolve(%s,%s,%s,%d))",
                quote_literal_cstr(g.extra),quote_literal_cstr(g.src),
                quote_literal_cstr(g.dst),g.direction);
 }
 if(g.hops){
  need(native||(!g.reply&&!g.direction&&g.hops==2));
  appendStringInfo(&s,"with root as (select v from %s where id=$1), circle as (",root);
  if(native)appendStringInfo(&s,"select v from public.pgadj_reach('public.sfadj',array(select v from root),%s,%d,%d) t(v)",
                   kind,g.direction==1?0:g.direction==-1?1:2,g.hops);
  else appendStringInfoString(&s,"with firsthop as (select d v from public.e where s=(select v from root) and k=1 union select s from public.e where d=(select v from root) and k=1) select v from firsthop union select d from firsthop join public.e on s=v and k=1 union select s from firsthop join public.e on d=v and k=1");
  appendStringInfoString(&s,") ");
 }
 appendStringInfoString(&s,g.distinct?"select distinct ":"select ");
 for(int i=0;i<g.n;i++)appendStringInfo(&s,"%s%s",i?",":"",g.fields[i]);
 if(g.hops)appendStringInfo(&s," from circle join %s f using(v)",dest);
 else{
  appendStringInfo(&s," from %s u cross join lateral (",root);
  if(native&&g.author)appendStringInfoString(&s,"select x.dst from public.a56_expand('public.sfadj',array[u.v],2,'OUT') x");
  else if(native)appendStringInfo(&s,"select x.dst,z.ts from public.a56_expand('public.sfadj',array[u.v],%s,'%s') x join public.e z on z.ctid=x.et",kind,g.direction==1?"OUT":g.direction==-1?"IN":"BOTH");
  else{
   if(g.direction>=0)appendStringInfo(&s,"select d dst,ts from public.e where s=u.v and k=%s",kind);
   if(!g.direction)appendStringInfoString(&s," union all ");
   if(g.direction<=0)appendStringInfo(&s,"select s dst,ts from public.e where d=u.v and k=%s%s",kind,g.direction?"":" and s<>d");
  }
  appendStringInfo(&s,") h join %s f on f.v=h.dst where u.id=$1",dest);
 }
 for(int i=0;i<g.k;i++)appendStringInfo(&s,"%s%s",i?",":" order by ",g.sort[i]);
 if(g.limit>=0)appendStringInfo(&s," limit %d",g.limit);
 return s.data;
}
PG_FUNCTION_INFO_V1(pgadj_compile);
Datum pgadj_compile(PG_FUNCTION_ARGS){
 GraphIR ir=bind_graph(parse_cypher(text_to_cstring(PG_GETARG_TEXT_PP(0))));
 PG_RETURN_TEXT_P(cstring_to_text(lower_graph(ir,PG_GETARG_BOOL(1))));
}
