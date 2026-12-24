#ifndef PGADJ_BINDER_H
#define PGADJ_BINDER_H
#include "nodes/pg_list.h"
#include "utils/jsonb.h"
extern void pgadj_bind_tree(StringInfo dest, List *clauses, Jsonb *catalog, Jsonb *params);
#endif
