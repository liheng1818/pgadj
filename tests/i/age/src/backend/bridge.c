#include "postgres.h"
#include "miscadmin.h"
#include "fmgr.h"
#include "utils/builtins.h"
#include "utils/json.h"
#include "nodes/cypher_nodes.h"
#include "parser/cypher_parser.h"
#include "../../names.inc"
PG_MODULE_MAGIC;
ExtensibleNode *_new_ag_node(Size size, ag_node_tag tag){
 if(tag<=0||tag>=lengthof(node_names)||size<sizeof(ExtensibleNode))elog(ERROR,"invalid AST node");
 ExtensibleNode *n=palloc0(size);
 NodeSetTag(n,T_ExtensibleNode);n->extnodename=node_names[tag];return n;
}
void pfree_if_not_null(void *p){if(p)pfree(p);}
static void name(StringInfo s,const char *str){
 if(str)escape_json(s,str);else appendStringInfoString(s,"null");
}
static void dump(StringInfo s,Node *n){
 check_stack_depth();
 if(!n){appendStringInfoString(s,"null");return;}
 if(IsA(n,List)){
  ListCell *lc;bool first=true;appendStringInfoChar(s,'[');
  foreach(lc,(List*)n){
   if(!first)appendStringInfoChar(s,',');
   first=false;dump(s,lfirst(lc));
  }
  appendStringInfoChar(s,']');return;
 }
 if(IsA(n,String)){name(s,strVal(n));return;}
 if(IsA(n,A_Const)){
  A_Const *v=(A_Const*)n;
  if(!v->isnull&&IsA(&v->val,Integer)){appendStringInfo(s,"%d",intVal(&v->val));return;}
  if(!v->isnull&&IsA(&v->val,String)){name(s,strVal(&v->val));return;}
 }
 #define field(k,x) do{appendStringInfoString(s,",\"" k "\":");dump(s,(Node*)(x));}while(0)
 #define textfield(k,x) do{appendStringInfoString(s,",\"" k "\":");name(s,x);}while(0)
 appendStringInfoString(s,"{\"kind\":");
 if(IsA(n,ExtensibleNode))name(s,((ExtensibleNode*)n)->extnodename);
 else appendStringInfo(s,"%d",nodeTag(n));
 if(is_ag_node(n,cypher_match)){
  cypher_match *x=(void*)n;field("pattern",x->pattern);field("where",x->where);
 }else if(is_ag_node(n,cypher_return)){
  cypher_return *x=(void*)n;appendStringInfo(s,",\"distinct\":%s",x->distinct?"true":"false");
  field("items",x->items);field("order",x->order_by);field("limit",x->limit);
 }else if(is_ag_node(n,cypher_path)){field("path",((cypher_path*)n)->path);}
 else if(is_ag_node(n,cypher_node)){
  cypher_node *x=(void*)n;textfield("name",x->name);textfield("label",x->label);field("props",x->props);
 }else if(is_ag_node(n,cypher_relationship)){
  cypher_relationship *x=(void*)n;textfield("name",x->name);textfield("label",x->label);
  textfield("direction",x->dir==1?"OUT":x->dir==-1?"IN":"BOTH");field("range",x->varlen);
 }else if(is_ag_node(n,cypher_param)){textfield("parameter",((cypher_param*)n)->name);}
 else if(is_ag_node(n,cypher_map)){field("entries",((cypher_map*)n)->keyvals);}
 /* pgadj 0.8-I diagnostic: show the raw VLE rewrite, never evaluate it. */
 else if(IsA(n,FuncCall)){
  FuncCall *x=(FuncCall*)n;field("function",x->funcname);field("args",x->args);
 }
 else if(IsA(n,A_Indices)){A_Indices *x=(void*)n;field("min",x->lidx);field("max",x->uidx);}
 else if(IsA(n,ResTarget)){field("expr",((ResTarget*)n)->val);}
 else if(IsA(n,ColumnRef)){field("column",((ColumnRef*)n)->fields);}
 else if(IsA(n,A_Indirection)){A_Indirection *x=(void*)n;field("base",x->arg);field("property",x->indirection);}
 else if(IsA(n,A_Expr)){A_Expr *x=(void*)n;field("op",x->name);field("left",x->lexpr);field("right",x->rexpr);}
 else if(IsA(n,SortBy)){SortBy *x=(void*)n;field("expr",x->node);appendStringInfo(s,",\"sort\":%d",x->sortby_dir);}
 appendStringInfoChar(s,'}');
}
PG_FUNCTION_INFO_V1(pgadj_parse);
Datum pgadj_parse(PG_FUNCTION_ARGS){
 List *l=parse_cypher(text_to_cstring(PG_GETARG_TEXT_PP(0)));
 if(list_length(l)<2||llast(l))elog(ERROR,"expected query");
 StringInfoData s;initStringInfo(&s);
 dump(&s,(Node*)list_truncate(l,list_length(l)-1));
 PG_RETURN_DATUM(DirectFunctionCall1(jsonb_in,CStringGetDatum(s.data)));
}
