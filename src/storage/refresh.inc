/* Restore a cover only from a rechecked, all-visible heap tuple. No SPI,
 * no user expressions. A historical snapshot preventing ALL_VISIBLE keeps
 * the root tagged. Never use this flag alone to bless an old cached value. */
static bool
refresh_one(Builder *ctx,Relation vi,uint64 vid,uint64 pos,Buffer *vm)
{
    Address a=address(ctx->meta.flags,vid);
    Buffer b=ReadBuffer(ctx->store,a.blk);
    Buffer heapvm=*vm;
    Page p;
    ItemPointerData tagged,root;
    bool null=false,has_tail,ok;
    uint64 scalar=0;
    GenericXLogState *wal;
    HeapGate *g=&ctx->gate;
    LockBuffer(b,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);
    if(!node_identity(p,&ctx->meta,a.blk,RelationGetRelid(g->heap)))
        GUARD_ERROR("wrong NODE at VACUUM");
    memcpy(&tagged,p+a.off,6);
    has_tail=ctx->extra && get_ref(p+a.off+16).block;
    if(!invalidated(tagged) || history_link(p+a.off+8)!=pos){
        UnlockReleaseBuffer(b);
        return true;
    }
    LockBuffer(b,BUFFER_LOCK_UNLOCK);
    root=untag(tagged);
    locator_open(g);
    ok=candidate(g,root,vid,0,SnapshotSelf) ||
       walk_locators(g,vi,ctx->meta.generation,pos,vid,0,SnapshotSelf,&root);
    if(!ok){
        /* The writer gate is held. No currently live row. An older snapshot
         * may still need the chain, so leave it untouched and reachable.
         * A future VID reuse will append its own pending entry. */
        ReleaseBuffer(b);
        return false;
    }
    ok=VM_ALL_VISIBLE(g->heap,ItemPointerGetBlockNumber(&root),&heapvm);
    *vm=heapvm;
    if(!ok){
        ExecClearTuple(g->vslot);
        ReleaseBuffer(b);
        return false;
    }
    if(ctx->meta.vertex_attr){
        Datum value=slot_getattr(g->vslot,ctx->meta.vertex_attr,&null);
        if(!null) scalar=DatumGetInt64(value);
    }
    if(has_tail) encode_tail(ctx,g->vslot);
    ExecClearTuple(g->vslot);
    wal=GenericXLogStart(ctx->store);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    if(memcmp(p+a.off,&tagged,6) || history_link(p+a.off+8)!=pos) GUARD_ERROR("concurrent NODE change");
    memcpy(p+a.off,&root,6);
    s64(p+a.off+8,scalar);
    if(null) OCTET(p,NULL_POS,a)|=OBIT(a);
    else OCTET(p,NULL_POS,a)&=~OBIT(a);
    if(has_tail) memcpy(p+a.off+X1_BYTES,ctx->tail,sizeof(ctx->tail));
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    return true;
}

void
pgadj_vacuum_inline(Relation vi,Relation heap)
{
    Buffer b,vm=InvalidBuffer;
    LocatorMeta log;
    GraphHeader h;
    Builder ctx={0};
    AttrNumber extra[3];
    int start;
    uint64 swept;
    bool pending=false;
    Locator *batch;
    if(RelationGetNumberOfBlocks(vi)<2) return;
    b=ReadBuffer(vi,0);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    h=*header(BufferGetPage(b));
    UnlockReleaseBuffer(b);
    if(h.role!=VERTEX_BIND || !h.flags) return;
    if(h.magic!=GRAPH_MAGIC || h.owner!=RelationGetRelid(heap) ||
       h.self!=RelationGetRelid(vi) || h.kind!=META_PAGE)
        GUARD_ERROR("invalid vertex binding at VACUUM");
    log=locator_meta(vi);
    if(!log.entries) return;
    ctx.store=open_part(log.peer,NODE,RowExclusiveLock);
    ctx.meta=check_page(ctx.store,0,h.graph,h.generation,NODE,InvalidOid);
    if(ctx.meta.nentries!=h.owner || locator_meta(ctx.store).peer!=h.self)
        GUARD_ERROR("wrong NODE binding at VACUUM");
    ctx.gate.heap=heap;
    ctx.gate.node=ctx.store;
    start=2+(ctx.meta.vertex_attr!=0);
    if(vi->rd_index->indnatts==start+3){
        for(int j=0;j<3;j++) extra[j]=vi->rd_index->indkey.values[start+j];
        ctx.extra=extra;
    }
    swept=log.swept;
    batch=palloc_array(Locator,LOC_CAP);
    /* A writer owns RowExclusive on the vertex heap until transaction end.
     * Never wait for it; guard at most one history page per acquisition.
     * Readers with AccessShare remain concurrent. */
    for(uint64 pos=log.swept+1;pos<=log.entries;){
        uint64 stop=Min(log.entries,((pos-1)/LOC_CAP+1)*LOC_CAP);
        BlockNumber blk=1+(pos-1)/LOC_CAP;
        unsigned off=(pos-1)%LOC_CAP,n=stop-pos+1;
        Page page;
        CHECK_FOR_INTERRUPTS();
        if(!ConditionalLockRelation(heap,ShareLock)) break;
        ctx.gate.blocks=RelationGetNumberOfBlocks(heap);
        /* Copy one immutable, published range. Release the page lock
         * before following any chain or checking a heap VM bit. */
        b=ReadBuffer(vi,blk);
        LockBuffer(b,BUFFER_LOCK_SHARE);
        page=BufferGetPage(b);
        check_locator(page,vi,blk,h.generation);
        if(header(page)->count<off+n) GUARD_ERROR("unpublished VACUUM locator");
        memcpy(batch,LOC_META(page)+off,n*sizeof(Locator));
        UnlockReleaseBuffer(b);
        for(unsigned i=0;pos<=stop;pos++,i++){
            Locator e=batch[i];
            if(e.prev>=pos || e.pad) GUARD_ERROR("invalid VACUUM locator link");
            if(!e.vid || e.vid>ctx.meta.marker) GUARD_ERROR("bad TID history owner");
            if(!refresh_one(&ctx,vi,e.vid,pos,&vm)) pending=true;
            if(!pending) swept=pos;
        }
        if(ctx.gate.vscan){
            ExecClearTuple(ctx.gate.vslot);
            table_index_fetch_reset(ctx.gate.vscan);
        }
        UnlockRelation(heap,ShareLock);
    }
    if(BufferIsValid(vm)) ReleaseBuffer(vm);
    locator_close(&ctx.gate);
    /* Nonblocking. The heap lock excludes appenders, the short page lock
     * excludes stale readers between copying a NODE link and following it.
     * Registered old snapshots keep the affected VM bit clear. */
    pfree(batch);
    if(swept==log.entries && ConditionalLockRelation(heap,ShareLock)){
        if(ConditionalLockPage(vi,0,ExclusiveLock)){
            GenericXLogState *wal=GenericXLogStart(vi);
            Page p;
            b=ReadBuffer(vi,0);
            LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
            p=GenericXLogRegisterBuffer(wal,b,0);
            if(LOC_INFO(p)->entries==swept){
                LOC_INFO(p)->entries=LOC_INFO(p)->swept=0;
                LOC_INFO(p)->cycles++;
                GenericXLogFinish(wal);
                swept=0;
            }else GenericXLogAbort(wal);
            UnlockReleaseBuffer(b);
            UnlockPage(vi,0,ExclusiveLock);
        }
        UnlockRelation(heap,ShareLock);
    }
    if(swept>log.swept){
        GenericXLogState *wal=GenericXLogStart(vi);
        Page p;
        b=ReadBuffer(vi,0);
        LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
        p=GenericXLogRegisterBuffer(wal,b,0);
        LOC_INFO(p)->swept=Max(LOC_INFO(p)->swept,swept);
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(b);
    }
    relation_close(ctx.store,NoLock);
}
