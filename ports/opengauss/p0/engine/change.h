#pragma once

static void changedBinding()
{
    ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                   errmsg("pgadj: graph binding changed, retry transaction")));
}

// Materialize one old row under a kernel-provided snapshot. A wait must
// never retarget a graph mutation to a different physical address.
struct Change {
    graphDml::WriteTarget target;
    TupleTableSlot *old,*row;
    ItemPointerData tid;
    Relation rel;
    void open(const char *name, ItemPointerData address, bool deleting, Snapshot view) {
        tid=address;
        rel=graphRelation(name,RowExclusiveLock);
        if (pg_class_aclcheck(RelationGetRelid(rel),GetUserId(),deleting ? ACL_DELETE : ACL_UPDATE)!=ACLCHECK_OK)
            ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),errmsg("pgadj: cannot modify %s",name)));
        target.open(rel);
        target.estate->es_snapshot=view;
        old=target.slot();
        if (!graphDml::getTid(rel,tid,old,view)) changedBinding();
        // DELETE already takes its own Ustore tuple lock. The graph guard
        // (pair, lifetime or physical owner) protects the checked binding
        // through ExecSimpleRelationDelete. Avoid a second FOR UPDATE step
        // on the same TID, especially after an off-page update.
        if (!deleting) {
            graphDml::lockTuple(target,tid);
            row=target.slot();
            for (int i=0;i<rel->rd_att->natts;i++)
                row->tts_values[i]=tableam_tslot_getattr(old,i+1,&row->tts_isnull[i]);
        }
    }
    UHeapTuple before() { return (UHeapTuple)old->tts_tuple; }
    int64 word(int i) { return DatumGetInt64(required(rel,before(),i+1)); }
    void erase() {
        EPQState epq={};
        EvalPlanQualInit(&epq,target.estate,nullptr,NIL,-1);
        EvalPlanQualSetSlot(&epq,old);
        ExecSimpleRelationDelete(target.estate,&epq,old,&target.part);
        EvalPlanQualEnd(&epq);
        target.close();
    }
    UHeapTuple apply(bool fixed) {
        ExecStoreVirtualTuple(row);
        graphDml::update(target,old,row);
        if (fixed && !ItemPointerEquals(&tid,tableam_tops_get_t_self(rel,row->tts_tuple)))
            elog(ERROR,"pgadj: fixed graph record relocated");
        return (UHeapTuple)row->tts_tuple;
    }
    void finish() { target.close(); }
};

static int64 storeRef(Store kind,ItemPointer tid)
{
    if (!ItemPointerIsValid(tid)) elog(ERROR,"pgadj: missing storage position");
    return (int64(kind)<<STORE_SHIFT) | (int64(ItemPointerGetBlockNumber(tid))<<BLOCK_SHIFT)
           | ItemPointerGetOffsetNumber(tid);
}

static void retireStore(int64 owner,int64 ref,Snapshot view)
{
    int k=kind(ref);
    if (k!=Dense && k!=XD) elog(ERROR,"pgadj: invalid store for retirement");
    Change w={};
    w.open(names[k],position(ref),true,view);
    if (k==Dense) {
        if (w.word(1)!=owner) changedBinding();
    } else {
        Frame f={};
        int n=readArray(DatumGetArrayTypeP(required(w.rel,w.before(),1)),f.w);
        f.check(n,owner);
    }
    w.erase();
}

// An unchanged XD size does not require touching the X1 unless the root
// changes. All writes and retirements are part of the caller's statement.
static void publishSparse(int64 owner,const int64 *x,const Frame &before,const Frame &after,
                          int64 root,Snapshot view)
{
    int64 prior=x[4],next=0;
    if (after.capacity()>INLINE) {
        auto payload=PointerGetDatum(after.array());
        if (prior && before.capacity()==after.capacity()) {
            Change w={};
            w.open("xd",position(prior),false,view);
            Frame check={};
            int n=readArray(DatumGetArrayTypeP(required(w.rel,w.before(),1)),check.w);
            check.check(n,owner);
            if (memcmp(check.w,before.w,n*sizeof(int64))) changedBinding();
            w.row->tts_values[0]=payload;
            w.apply(true);
            w.finish();
            if (root==x[5]) return;
            next=prior;
        } else {
            InsertRow xd={};
            xd.open("xd");
            xd.set("payload",INT8ARRAYOID,payload);
            xd.insert();
            auto addr=xd.target.finish(xd.row);
            next=storeRef(XD,addr);
            pfree(addr);
        }
    }
    Change w={};
    w.open("x1",position(owner),false,view);
    if (w.rel->rd_att->natts!=16 || x[0]) changedBinding();
    for (int i=0;i<16;i++) if (w.word(i)!=x[i]) changedBinding();
    w.row->tts_values[4]=Int64GetDatum(next);
    w.row->tts_values[5]=Int64GetDatum(root);
    for (int i=0;i<2*INLINE;i++)
        w.row->tts_values[i+6]=Int64GetDatum(next ? 0 : after.w[HEADER+i]);
    w.apply(true);
    w.finish();
    if (prior && prior!=next) retireStore(owner,prior,view);
}

static int sparseCapacity(int n,int previous=INLINE)
{
    if (n<0 || n>MAX_ARCS) elog(ERROR,"pgadj: invalid sparse capacity");
    if (previous==94 && n>46) return 94;
    if (previous>=62 && n>22 && n<=62) return 62;
    if (previous>=30 && n>10 && n<=30) return 30;
    if (previous>=14 && n>3 && n<=14) return 14;
    return n<=5 ? INLINE : n<=14 ? 14 : n<=30 ? 30 : n<=62 ? 62 : 94;
}

static int64 storeBlock(const DenseBlock &img,int64 ref,Snapshot view)
{
    if (img.w[0]<INTERNAL || img.w[0]>-1 || kind(img.w[1])!=X1)
        elog(ERROR,"pgadj: invalid Dense image");
    if (ref && (kind(ref)!=Dense || img.tag()==BRANCH))
        elog(ERROR,"pgadj: invalid Dense update");
    auto rel=graphRelation("dense",RowExclusiveLock);
    if (pg_class_aclcheck(RelationGetRelid(rel),GetUserId(),ref ? ACL_UPDATE : ACL_INSERT)!=ACLCHECK_OK)
        ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),errmsg("pgadj: cannot write Dense")));
    if (rel->rd_att->natts!=128) elog(ERROR,"pgadj: unexpected Dense width");
    graphDml::WriteTarget target={};
    target.open(rel);
    target.estate->es_snapshot=view;
    auto row=target.slot();
    for (int i=0;i<128;i++) {
        auto attr=TupleDescAttr(rel->rd_att,i);
        if (attr->attisdropped || attr->atttypid!=INT8OID || !attr->attnotnull)
            elog(ERROR,"pgadj: unexpected Dense column");
        row->tts_values[i]=Int64GetDatum(img.w[i]);
        row->tts_isnull[i]=false;
    }
    ExecStoreVirtualTuple(row);
    if (!ref) ExecSimpleRelationInsert(target.estate,row,&target.part);
    else {
        auto tid=position(ref);
        auto old=target.slot();
        if (!graphDml::getTid(rel,tid,old,view)) elog(ERROR,"pgadj: missing Dense block");
        graphDml::lockTuple(target,tid);
        auto word=[&](int i) {
            bool missing;
            Datum v=tableam_tslot_getattr(old,i+1,&missing);
            if (missing) elog(ERROR,"pgadj: null Dense column");
            return DatumGetInt64(v);
        };
        int64 tag=word(0);
        bool headChange=(tag==SHARD || tag==TREE) && (img.tag()==SHARD || img.tag()==TREE);
        if ((tag!=img.tag() && !headChange) || word(1)!=img.w[1] || word(2)!=img.w[2] || word(4)!=img.w[4])
            elog(ERROR,"pgadj: stale Dense owner, type or ordinal");
        graphDml::update(target,old,row);
    }
    auto actual=target.finish(row);
    int64 result=(int64(Dense)<<STORE_SHIFT) | (int64(ItemPointerGetBlockNumber(actual))<<BLOCK_SHIFT)
                 | ItemPointerGetOffsetNumber(actual);
    if (ref && result!=ref) elog(ERROR,"pgadj: Dense shard moved");
    pfree(actual);
    return result;
}
