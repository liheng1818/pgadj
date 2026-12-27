#pragma once

// Caller holds the exclusive business key. Other DETACH operations may
// still remove a common edge while we are waiting for its peer guard.
static void removeVertex(const Endpoint &vertex,bool detach)
{
    int64 x=vertex.x;
    Items<int64> guards={};
    guards.add(x);
    Reader probe;
    probe.snapshot=GetLatestSnapshot();
    auto scan=(NeighborCursor*)palloc0(sizeof(NeighborCursor));
    scan->start(probe,x,-1,0,0,-1);
    int64 v[4];
    while (scan->next(probe,v)) {
        if (!detach) elog(ERROR,"pgadj: vertex still has relationships");
        guards.add(v[0]);
    }
    probe.close();
    guards.sort([](int64 a,int64 b){return a<b;});
    for (int i=0;i<guards.n;i++)
        if (!i || guards.v[i]!=guards.v[i-1]) lockOwner(guards.v[i],false);

    Reader r;
    r.snapshot=GetLatestSnapshot();
    int64 words[16];
    r.load(x,X1,words);
    if (words[0] || words[2]!=vertex.key) changedBinding();
    *scan=NeighborCursor{};
    scan->start(r,x,-1,0,0,-1);
    Topology peers={};
    while (scan->next(r,v)) {
        CHECK_FOR_INTERRUPTS();
        if (!detach || !std::binary_search(guards.v,guards.v+guards.n,v[0])) changedBinding();
        int64 s=v[3]<0 ? v[0] : x,d=v[3]<0 ? x : v[0];
        Change edge={};
        edge.open("edge",edgePosition(v[1]),true,r.snapshot);
        verifyEdge(edge.rel,edge.before(),s,d,v[2]);
        edge.erase();
        if (v[0]!=x) peers.side(v[0],x,v[2],v[3]<0 ? v[1] : -v[1],0);
    }
    if (words[5]) {
        DenseCursor old(r,x,DenseCursor::REFS);
        old.visit(words[5]);
        for (int i=0;i<old.used;i++) retireStore(x,DatumGetInt64(old.values[i]),r.snapshot);
    }
    if (words[4]) retireStore(x,words[4],r.snapshot);
    r.close();
    peers.publish(true);
    Change root={};
    root.open("x1",position(x),true,GetLatestSnapshot());
    if (root.word(0) || root.word(2)!=vertex.key) changedBinding();
    root.erase();
    Change person={};
    person.open("person",vertex.row->ctid,true,GetLatestSnapshot());
    if (DatumGetInt64(required(person.rel,person.before(),graphAtt(person.rel,"x1ref",INT8OID)))!=x)
        changedBinding();
    person.erase();
}

static int maintainVertex(int64 key)
{
    checkGraphWriter();
    if (!DatumGetBool(DirectFunctionCall1(pg_try_advisory_xact_lock_shared_int8,Int64GetDatum(key))))
        return -1;
    Endpoint vertex={};
    auto person=graphRelation("person");
    bool exists=byKey(person,key,vertex,GetLatestSnapshot());
    relation_close(person,AccessShareLock);
    if (!exists) return 0;
    int64 x=vertex.x;
    if (!DatumGetBool(DirectFunctionCall2(pg_try_advisory_xact_lock_int4,
        Int32GetDatum(int32(x>>24)),Int32GetDatum(int32(x&0xffffff))))) return -1;
    Reader r;
    r.snapshot=GetLatestSnapshot();
    int64 words[16];
    r.load(x,X1,words);
    if (words[2]!=key) changedBinding();
    int changed=0;
    if (words[5]) {
        Directory dir={};
        dir.reader=&r;
        dir.x=x;
        dir.load(words[5],words[1]);
        Frame before={};
        r.sparse(x,words,before);
        auto sparse=Topology::sparse(before);
        bool replace=false;
        changed=dir.maintain(sparse,replace);
        if (replace) {
            publishSparse(x,words,before,Topology::frame(x,sparse),dir.build(),r.snapshot);
            dir.releasePages();
        }
    }
    r.close();
    return changed;
}
