struct Entity {
    bool lookup(int64 key)
    {
        {
            Relation rel=graphRelation("person");
            IndexAccess path={};
            if (!path.open(rel,graphAtt(rel,"kid",INT8OID),2,Int64GetDatum(key)))
                elog(ERROR,"pgadj: missing vertex UBTree");
            path.seek(Int64GetDatum(key));
            auto row=path.next();
            bool found=row!=nullptr;
            path.close();
            relation_close(rel,AccessShareLock);
            return found;
        }

    }
};
struct Row {
    Datum data[MAX_OUTPUTS];
    bool missing[MAX_OUTPUTS];
};
struct Result {
    Row *rows;
    int size;
    MemoryContext context;
};
