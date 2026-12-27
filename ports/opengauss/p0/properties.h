#pragma once
namespace {
struct Native {
    GraphPlan &p;
    TupleDesc desc;
    Result &out;
    Owner owners[EXTRA+MAX_PROPS];
    Oid oids[EXTRA+MAX_PROPS];

    void metadata() {
        owners[SOURCE_KEY]=owners[SOURCE_TS]=SRC;
        owners[PEER_KEY]=DST;
        owners[REL_TS]=owners[REL_OBJECT]=owners[TYPE_NAME]=REL;
        owners[SOURCE_OBJECT]=owners[SOURCE_LABELS]=SRC;
        owners[PEER_OBJECT]=owners[PEER_LABELS]=DST;
        if (!p.nprops) return;
        Relation vertices=nullptr,edges=nullptr;
        for (int i=0;i<p.nprops;i++) {
            Property prop=p.props[i];
            int f=EXTRA+i;
            owners[f]=prop.owner;
            Relation &r=prop.owner==REL ? edges : vertices;
            if (!r) r=graphRelation(prop.owner==REL ? "edge" : "person");
            auto a=TupleDescAttr(r->rd_att,graphAtt(r,prop.name)-1);
            auto tuple=SearchSysCache1(TYPEOID,ObjectIdGetDatum(a->atttypid));
            if (!HeapTupleIsValid(tuple)) elog(ERROR,"pgadj: unknown column type");
            auto type=(Form_pg_type)GETSTRUCT(tuple);
            if (type->typnamespace!=PG_CATALOG_NAMESPACE || type->typtype!='b' ||
                !strchr("NBSDTAIVUC",type->typcategory)) elog(ERROR,"pgadj: unmapped property %s",prop.name);
            oids[f]=a->atttypid;
            ReleaseSysCache(tuple);
        }
        if (vertices) relation_close(vertices,AccessShareLock);
        if (edges) relation_close(edges,AccessShareLock);
    }
};
#include "write.h"
}
