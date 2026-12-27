// P1-0. Keep the openGauss planner ABI separate from both the Lite reader
// shims and the PG18 parser. The extension owns the callbacks for its lifetime.
#include "postgres.h"
#include "fmgr.h"
extern "C" {
PG_FUNCTION_INFO_V1(p1_enable_graph_expand);
}
#include "executor/executor.h"
#include "executor/node/nodeExtensible.h"
#include "miscadmin.h"


namespace {
char name[] = "pgadj.GraphExpand";
Node* createState(ExtensiblePlan*)
{
    elog(ERROR, "pgadj: no GraphExpand path installed");
    return nullptr;
}
ExtensiblePlanMethods plans = {name, createState};

// The methods hash belongs to the process, whereas planner hooks are TLS.
// Serialize only first registration, including concurrent first connections.
pthread_mutex_t registration = PTHREAD_MUTEX_INITIALIZER;
void registerPlan()
{
    pthread_mutex_lock(&registration);
    PG_TRY();
    {
        // Standalone backends skip PostmasterMain's initialization.
        if (!IsUnderPostmaster) InitExtensiblePlanMethodsHashTable();
        auto existing = GetExtensiblePlanMethods(name, true);
        if (!existing) RegisterExtensiblePlanMethods(&plans);
        if (GetExtensiblePlanMethods(name, false) != &plans)
            elog(ERROR, "pgadj: conflicting GraphExpand provider");
    }
    PG_CATCH();
    {
        pthread_mutex_unlock(&registration);
        PG_RE_THROW();
    }
    PG_END_TRY();
    pthread_mutex_unlock(&registration);
}
}

extern "C" Datum p1_enable_graph_expand(PG_FUNCTION_ARGS)
{
    registerPlan();
    PG_RETURN_BOOL(true);
}
