// The private grammar operates entirely in the caller's memory context.
#include "og7.h"
extern int GetDatabaseEncoding();
extern "C" {
void *og_alloc(size_t n) { return palloc(n); }
void *og_resize(void *ptr,size_t n) { return repalloc(ptr,n); }
void og_free(void *ptr) { if (ptr) pfree(ptr); }
int og_encoding() { return GetDatabaseEncoding(); }
void og_parse_error(const char *msg) {
    ereport(ERROR,(errcode(ERRCODE_SYNTAX_ERROR),errmsg("pgadj Cypher: %s",msg)));
    __builtin_unreachable();
}
}
