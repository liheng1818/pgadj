// Only live named path / relationship-list projections retain a trail.
// Restore the original order even when the optimizer seeded the middle or
// traversed an edge in reverse. Identity keys never leave this statement.
struct Trail {
    int count;
    int64 *refs;
    Datum *objects;
    bytea *identity;

    void save(const MatchProgram &p,const MatchWalk &walk,int slot,const int64 *values) {
        const bool path=p.slots[slot].kind==GM_PATH;
        const int n=int(values[slot]);
        if (n<0 || n>(1<<24)) elog(ERROR,"pgadj: path result too large");
        count=path ? n*2+1 : n;
        identity=(bytea*)palloc(VARHDRSZ+sizeof(int64)*(n+(path ? 1 : 0)));
        SET_VARSIZE(identity,VARHDRSZ+sizeof(int64)*(n+(path ? 1 : 0)));
        if (!count) return;
        refs=(int64*)palloc(sizeof(int64)*count);
        objects=(Datum*)palloc(sizeof(Datum)*count);
        if (!p.nsteps) refs[0]=values[p.anchor];
        int starts[GM_STEPS]={},ends[GM_STEPS]={};
        for (int i=0;i<walk.used;i++) {
            const WalkFrame &f=walk.stack[i];
            int ord=p.steps[f.step].ordinal;
            if (!f.depth) starts[ord]=i;
            ends[ord]=i;
        }
        int at=0;
        for (int j=0;j<p.nsteps;j++) {
            int lo=starts[j],hi=ends[j];
            const MatchStep &step=p.steps[walk.stack[lo].step];
            if (!path && step.edge!=slot) continue;
            int dir=step.reversed ? -1 : 1;
            int i=dir==1 ? lo : hi;
            if (path && !j) refs[at++]=walk.stack[i].node;
            for (int k=lo;k<hi;k++,i+=dir) {
                refs[at++]=walk.stack[dir==1 ? i+1 : i].incoming;
                if (path) refs[at++]=walk.stack[i+dir].node;
            }
        }
        if (p.nsteps && at!=count) elog(ERROR,"pgadj: inconsistent path length");
        char *key=VARDATA(identity);
        auto put=[&](int i) { memcpy(key,refs+i,sizeof(int64)); key+=sizeof(int64); };
        if (path) put(0);
        for (int i=path ? 1 : 0;i<count;i+=path ? 2 : 1) put(i);
    }

    Datum render(bool path) const {
        StringInfoData json;
        initStringInfo(&json);
        appendStringInfoString(&json,path ? "{\"kind\":\"path\",\"elements\":[" : "[");
        for (int i=0;i<count;i++) {
            if (i) appendStringInfoChar(&json,',');
            appendStringInfoString(&json,DatumGetCString(DirectFunctionCall1(jsonb_out,objects[i])));
        }
        appendStringInfoString(&json,path ? "]}" : "]");
        return DirectFunctionCall1(jsonb_in,CStringGetDatum(json.data));
    }
};
