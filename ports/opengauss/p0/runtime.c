/*
 * Private PG18 syntax tree support for the pgadj grammar (src/cypher).
 * Compiled as C with hidden symbols. Only the host allocation and error
 * callbacks cross into openGauss. No PG backend objects cross that boundary.
 */
#include "postgres.h"
#include "nodes/makefuncs.h"
#include "nodes/cypher_nodes.h"
#include "parser/cypher_parser.h"
#include "parser/scansup.h"
#include "common/kwlookup.h"
#include "common/string.h"
#include "mb/pg_wchar.h"
#include "names.inc"
#include <errno.h>
#include <limits.h>

extern void *og_alloc(size_t size);
extern void *og_resize(void *ptr, size_t size);
extern void og_free(void *ptr);
extern void og_parse_error(const char *msg) __attribute__((noreturn));
extern int og_encoding(void);

void *palloc(Size size) { return og_alloc(size); }
void *palloc0(Size size) { return memset(og_alloc(size), 0, size); }
void *repalloc(void *ptr, Size size) { return og_resize(ptr, size); }
void pfree(void *ptr) { og_free(ptr); }
char *pnstrdup(const char *s, Size size) {
    Size n = strnlen(s, size);
    char *out = palloc(n+1);
    memcpy(out, s, n);
    out[n] = 0;
    return out;
}
char *pstrdup(const char *s) { return pnstrdup(s, strlen(s)); }

/* The scanner and GLR parser are reentrant. Error context must also be
 * per-thread on a threaded server. errfinish always leaves via the host. */
static _Thread_local char message[512];
#undef vsnprintf
bool errstart_cold(int level, const char *domain) { message[0]=0; return true; }
bool errstart(int level, const char *domain) { return errstart_cold(level, domain); }
static int format_error(const char *fmt, va_list ap) {
    vsnprintf(message, sizeof(message), fmt, ap);
    return 0;
}
int errmsg(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    format_error(fmt, ap);
    va_end(ap);
    return 0;
}
int errmsg_internal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    format_error(fmt, ap);
    va_end(ap);
    return 0;
}
int errcode(int code) { return code; }
int errdetail(const char *fmt, ...) { return 0; }
int errhint(const char *fmt, ...) { return 0; }
int errposition(int pos) { return pos; }
void errfinish(const char *file, int line, const char *fn) {
    og_parse_error(*message ? message : "invalid Cypher");
}

int GetDatabaseEncoding(void) { return og_encoding(); }
int pg_utf_mblen(const unsigned char *s) {
    return *s < 0xc0 ? 1 : *s < 0xe0 ? 2 : *s < 0xf0 ? 3 : 4;
}
int pg_mbstrlen_with_len(const char *s, int len) {
    int n=0;
    for (int i=0; i<len && s[i]; ++i)
        if ((s[i]&0xc0)!=0x80) ++n;
    return n;
}
int strtoint(const char *s, char **end, int base) {
    long n = strtol(s,end,base);
    if (n<INT_MIN || n>INT_MAX) errno=ERANGE;
    return n<INT_MIN ? INT_MIN : n>INT_MAX ? INT_MAX : (int)n;
}
static unsigned char fold(unsigned char c) { return c>='A' && c<='Z' ? c+32 : c; }
int pg_strcasecmp(const char *a, const char *b) {
    while (*a && fold(*a)==fold(*b)) { ++a; ++b; }
    return fold(*a)-fold(*b);
}
int ScanKeywordLookup(const char *s, const ScanKeywordList *k) {
    size_t len = strlen(s);
    if (len > k->max_kw_len) return -1;
    int idx=k->hash(s,len);
    if (idx<0 || idx>=k->num_keywords || pg_strcasecmp(s,GetScanKeyword(idx,k))) return -1;
    return idx;
}
void truncate_identifier(char *s, int len, bool warn) {
    if (len>=NAMEDATALEN) og_parse_error("identifier too long");
}
char *downcase_truncate_identifier(const char *s, int len, bool warn) {
    char *out=pnstrdup(s,len);
    truncate_identifier(out,len,warn);
    for (int i=0; i<len; ++i) out[i]=fold(out[i]);
    return out;
}

/* Lists are local to the syntax tree; only pointer lists are used. */
List *lappend(List *l, void *v) {
    if (!l) {
        l=makeNode(List);
        l->max_length=4;
        l->elements=palloc(4*sizeof(ListCell));
    }
    if (l->length==l->max_length) {
        l->max_length*=2;
        l->elements=repalloc(l->elements,l->max_length*sizeof(ListCell));
    }
    l->elements[l->length++].ptr_value=v;
    return l;
}
List *list_make1_impl(NodeTag t,ListCell a) { return lappend(NULL,a.ptr_value); }
List *list_make2_impl(NodeTag t,ListCell a,ListCell b) { return lappend(list_make1_impl(t,a),b.ptr_value); }
List *lcons(void *v,List *l) {
    l=lappend(l,NULL);
    memmove(l->elements+1,l->elements,(l->length-1)*sizeof(ListCell));
    l->elements[0].ptr_value=v;
    return l;
}
List *list_concat(List *l,const List *r) {
    int n=list_length(r);
    for (int i=0;i<n;i++) l=lappend(l,list_nth(r,i));
    return l;
}
Integer *makeInteger(int v) { Integer *i=makeNode(Integer); i->ival=v; return i; }
String *makeString(char *s) { String *v=makeNode(String); v->sval=s; return v; }
FuncCall *makeFuncCall(List *name,List *args,CoercionForm fmt,int loc) {
    FuncCall *f=makeNode(FuncCall);
    f->funcname=name; f->args=args; f->funcformat=fmt; f->location=loc;
    return f;
}
Expr *makeBoolExpr(BoolExprType op,List *args,int loc) {
    BoolExpr *b=makeNode(BoolExpr);
    b->boolop=op; b->args=args; b->location=loc;
    return (Expr *)b;
}
A_Expr *makeA_Expr(A_Expr_Kind kind,List *name,Node *l,Node *r,int loc) {
    A_Expr *e=makeNode(A_Expr);
    e->kind=kind; e->name=name; e->lexpr=l; e->rexpr=r; e->location=loc;
    return e;
}
A_Expr *makeSimpleA_Expr(A_Expr_Kind kind,char *name,Node *l,Node *r,int loc) {
    return makeA_Expr(kind,list_make1(makeString(name)),l,r,loc);
}
DefElem *makeDefElem(char *name,Node *arg,int loc) {
    DefElem *d=makeNode(DefElem);
    d->defname=name; d->arg=arg; d->location=loc;
    return d;
}
TypeName *makeTypeName(char *name) {
    TypeName *t=makeNode(TypeName);
    t->names=list_make1(makeString(name)); t->typemod=-1;
    return t;
}
void *copyObjectImpl(const void *obj) {
    /* The grammar duplicates the integer in [*k] into both bounds.
     * This is the only copyObject call. Never shallow-copy pointer ASTs. */
    const A_Const *a=obj;
    if (!a || !IsA(a,A_Const) || a->isnull || !IsA(&a->val,Integer))
        og_parse_error("expected an integer path bound");
    A_Const *b=palloc(sizeof(*b));
    *b=*a;
    return b;
}

ExtensibleNode *_new_ag_node(Size size, ag_node_tag tag) {
    if (tag<=0 || tag>=lengthof(node_names) || size<sizeof(ExtensibleNode))
        og_parse_error("invalid parser node");
    ExtensibleNode *n=palloc0(size);
    NodeSetTag(n,T_ExtensibleNode);
    n->extnodename=node_names[tag];
    return n;
}
List *og_parse(const char *query) {
    if (strlen(query)>65536) og_parse_error("Cypher input exceeds 64 KiB");
    List *ast=parse_cypher(query);
    if (list_length(ast)<2 || llast(ast)) og_parse_error("expected one Cypher statement");
    return ast; /* The final NULL is the optional EXPLAIN slot. */
}
