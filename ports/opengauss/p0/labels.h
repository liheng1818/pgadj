/* The common grammar covers two labels and property SET/REMOVE. Recognize
 * additional labels on vertices and a single label-update clause in
 * the original token stream, preserving byte offsets for the shared parser.
 * String values, comments and delimited identifiers never become syntax. */
#include "parser/ag_scanner.h"

typedef struct {
    int location, count;
    const char *names[MAX_LABELS];
} LabelList;
typedef struct {
    LabelList extra[2], edit;
    int nodes;
    bool remove, update_only;
    const char *variable;
} LabelSyntax;

static bool punct(ag_token t,char c) {
    return t.type==AG_TOKEN_CHAR && t.value.c==c;
}
static bool ident(ag_token t) {
    return t.type==AG_TOKEN_IDENTIFIER || t.type==AG_TOKEN_BQIDENT;
}
static bool keyword(ag_token t,const char *s) {
    return t.type==AG_TOKEN_IDENTIFIER && pg_strcasecmp(t.value.s,s)==0;
}
static const char *label_syntax(const char *query,LabelSyntax *syntax) {
    size_t len=strlen(query);
    need(len<=65536,"Cypher input exceeds 64 KiB");
    if (!strchr(query,':')) return query;
    ag_scanner_t scan=ag_scanner_create(query);
    int n=0,capacity=64;
    ag_token *t=palloc((capacity+3)*sizeof(*t));
    for (;;) {
        ag_token tok=ag_scanner_next_token(scan);
        if (tok.type==AG_TOKEN_NULL) break;
        if (ident(tok)) {
            need(strlen(tok.value.s)<NAMEDATALEN,"label or variable too long");
            tok.value.s=pstrdup(tok.value.s);
        }
        if (n==capacity) {
            capacity*=2;
            t=repalloc(t,(capacity+3)*sizeof(*t));
        }
        t[n++]=tok;
    }
    ag_scanner_destroy(scan);
    char *edited=NULL;
    for (int i=0;i+3<n;i++) {
        bool node=punct(t[i],'(');
        if (!node && !keyword(t[i],"SET") && !keyword(t[i],"REMOVE")) continue;
        bool anonymous=node && punct(t[i+1],':');
        int colon=anonymous ? i+1 : i+2;
        if ((!anonymous && !ident(t[i+1])) || !punct(t[colon],':') || !ident(t[colon+1])) continue;
        int end=colon;
        while (end+1<n && punct(t[end],':') && ident(t[end+1])) end+=2;
        if (node && end<=colon+4) continue;
        // The grammar gives an omitted variable location -1. Only fold
        // additional anonymous labels for a standalone CREATE vertex.
        if (anonymous) need(i>0 && keyword(t[i-1],"CREATE"),"name multi-label MATCH vertices");
        need((end-colon)/2<=MAX_LABELS,"too many labels");
        int from;
        LabelList *list;
        if (node) {
            need(syntax->nodes<2,"too many labeled vertices");
            list=&syntax->extra[syntax->nodes++];
            list->location=anonymous ? -1 : t[i+1].location;
            from=colon+4;
        } else {
            need(!syntax->variable && (end==n || keyword(t[end],"RETURN") || punct(t[end],';')),
                 "use a single label SET or REMOVE clause");
            syntax->variable=t[i+1].value.s;
            syntax->remove=keyword(t[i],"REMOVE");
            syntax->update_only=end==n || (end+1==n && punct(t[end],';'));
            list=&syntax->edit;
            from=i;
        }
        for (int j=(node?from:i+2)+1;j<end;j+=2)
            list->names[list->count++]=t[j].value.s;
        if (!edited) edited=pstrdup(query);
        // The shared grammar requires a final clause. A label-only write
        // consumes its synthetic RETURN during binding and emits no rows.
        if (!node && syntax->update_only) {
            size_t pos=t[from].location;
            edited=repalloc(edited,pos+sizeof(" RETURN 0"));
            memcpy(edited+pos," RETURN 0",sizeof(" RETURN 0"));
            break;
        }
        int stop=end==n ? len : t[end].location;
        memset(edited+t[from].location,' ',stop-t[from].location);
        i=end-1;
    }
    return edited ? edited : query;
}
