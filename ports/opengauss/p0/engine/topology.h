#pragma once

// Accumulate all changes to one physical record before publishing it. This
// also covers many parallel relationships and DETACH touching the same peer.
struct Delta {
    int64 x,packed,prior,next,dest;
    int type() const { return int(uint64(packed)>>STORE_SHIFT); }
    int bucketIndex() const {
        int64 key=prior ? prior : next;
        return edgeBucket(key<0 ? -key : key);
    }
};
struct Topology {
    Items<Delta> edits;
    void side(int64 x,int64 peer,int type,int64 old,int64 next) {
        if (old==next) return;
        int64 packed=int64((uint64(type)<<STORE_SHIFT) | (uint64(peer)&TID_MASK));
        edits.add({x,packed,old,next,0});
    }
    void edge(int64 s,int64 d,int type,int64 old,int64 next) {
        if (old && next && edgeBucket(old)!=edgeBucket(next)) elog(ERROR,"pgadj: changed route");
        side(s,d,type,old,next);
        if (s!=d) side(d,s,type,-old,-next);
    }
    static void patch(Arcs &arcs,Delta *ops,int n) {
        for (int i=0;i<n;i++) {
            Delta &op=ops[i];
            if (!op.prior) { arcs.add({op.packed,op.next}); continue; }
            int j=0;
            while (j<arcs.n && (arcs.v[j].peer!=op.packed || arcs.v[j].edge!=op.prior)) ++j;
            if (j==arcs.n) changedBinding();
            if (op.next) arcs.v[j].edge=op.next;
            else arcs.v[j]=arcs.v[--arcs.n];
        }
    }
    static Arcs sparse(const Frame &f) {
        Arcs a={};
        for (int i=0;i<f.count();i++) a.add({f.w[HEADER+2*i],f.w[HEADER+2*i+1]});
        return a;
    }
    static Frame frame(int64 owner,Arcs a,int previous=INLINE) {
        Frame out={};
        out.w[1]=owner;
        out.w[2]=sparseCapacity(a.n,previous);
        out.w[3]=a.n;
        for (int i=0;i<a.n;i++) {
            out.w[HEADER+2*i]=a.v[i].peer;
            out.w[HEADER+2*i+1]=a.v[i].edge;
        }
        return out;
    }
    static int64 route(Reader &r,const Delta &op,int purpose=0) {
        DenseCursor c(r,op.x,DenseCursor::ARCS);
        return c.route(r.word(op.x,X1,5),op.type(),op.bucketIndex(),purpose);
    }
    static void partition(Directory &dir,Delta *v,int n,bool exclusive) {
        auto head=dir.get(v->dest);
        int type=v->type();
        if (head.type()!=type || (head.tag()!=SHARD && head.tag()!=TREE)) changedBinding();
        int slot=int(head.w[4]);
        if (slot<0 || slot>=BUCKETS) changedBinding();
        bool adding=n==1 && !v->prior;
        if (adding && head.tag()==TREE && !exclusive) {
            dir.appendTree(v->dest,head,{v->packed,v->next});
            return;
        }
        auto arcs=dir.collect(v->dest,type,slot,head.tag()==TREE);
        patch(arcs,v,n);
        if (exclusive && adding && arcs.n>PAIRS) {
            auto id=route(*dir.reader,*v,1);
            auto group=dir.get(id);
            int aliases=0;
            for (int i=0;i<BUCKETS;i++) aliases+=group.shard(i)==v->dest;
            if (aliases>1) { dir.split(id,v->dest,arcs); return; }
        }
        dir.shard(type,slot,arcs,v->dest);
    }
    static void owner(Reader &r,Delta *v,int n,bool exclusive) {
        int64 x[16];
        r.load(v->x,X1,x);
        Directory dir={};
        dir.reader=&r;
        dir.x=v->x;
        Frame before={};
        Arcs a={};
        bool dirty=false,replace=false;
        for (int i=0,j;i<n;i=j) {
            for (j=i+1;j<n && v[j].type()==v[i].type() && v[j].dest==v[i].dest;j++) {}
            if (v[i].dest>0) { partition(dir,v+i,j-i,exclusive); continue; }
            if (!exclusive) changedBinding();
            if (!dirty) {
                r.sparse(v->x,x,before);
                a=sparse(before);
                dirty=true;
            }
            if (!v[i].dest) patch(a,v+i,j-i);
            else {
                if (!replace) { dir.load(x[5],x[1]); replace=true; }
                Arcs compact={};
                int left=0;
                for (int k=0;k<dir.entries.n;k++) {
                    auto cur=dir.entries.v[k];
                    if (cur.type()==v[i].type()) compact.add(cur);
                    else dir.entries.v[left++]=cur;
                }
                dir.entries.n=left;
                patch(compact,v+i,j-i);
                dir.promoteType(v[i].type(),compact);
            }
        }
        if (dirty) {
            bool promote=a.n>MAX_ARCS;
            if (promote) {
                if (!replace) dir.load(x[5],x[1]);
                dir.promote(a);
                replace=true;
            }
            int64 root=replace ? dir.build() : x[5];
            Frame after=frame(v->x,a,promote ? INLINE : before.capacity());
            publishSparse(v->x,x,before,after,root,r.snapshot);
            if (replace) dir.releasePages();
        }
    }
    void publish(bool ownersHeld=false,bool freshPair=false) {
        if (!edits.n) return;
        auto less=[](Delta a,Delta b) {
            if (a.x!=b.x) return a.x<b.x;
            if (a.type()!=b.type()) return a.type()<b.type();
            return a.dest<b.dest;
        };
        edits.sort(less);
        Delta *v=edits.v;
        int n=edits.n;
        Items<int64> shards={};
        auto exclusive=(bool*)palloc0(n*sizeof(bool));
        // A shared owner freezes the shape. Probe for structural work before
        // taking the owner, then resolve the definitive route after waiting.
        for (int i=0,j;i<n;i=j) {
            for (j=i+1;j<n && v[j].x==v[i].x;j++) {}
            bool full=ownersHeld || freshPair;
            Reader probe;
            if (!full) {
                probe.snapshot=GetLatestSnapshot();
                for (int k=i;k<j;k++)
                    if (route(probe,v[k],v[k].prior ? 0 : 2)<=0) { full=true; break; }
            }
            probe.close();
            exclusive[i]=full;
            if (!ownersHeld && !freshPair) lockOwner(v[i].x,!full);
        }
        Reader r;
        r.snapshot=freshPair ? SnapshotSelf : GetLatestSnapshot();
        for (int i=0,j;i<n;i=j) {
            for (j=i;j<n && v[j].x==v[i].x;j++) {
                v[j].dest=route(r,v[j]);
                if (!exclusive[i]) {
                    if (v[j].dest<=0) changedBinding();
                    shards.add(v[j].dest);
                }
            }
        }
        r.close();
        shards.sort([](int64 a,int64 b){return a<b;});
        for (int i=0;i<shards.n;i++)
            if (!i || shards.v[i]!=shards.v[i-1]) lockOwner(shards.v[i],false);
        edits.sort(less);
        Reader finalRead;
        finalRead.snapshot=freshPair ? SnapshotSelf : GetLatestSnapshot();
        for (int i=0,j;i<n;i=j) {
            CHECK_FOR_INTERRUPTS();
            for (j=i+1;j<n && v[j].x==v[i].x;j++) {}
            owner(finalRead,v+i,j-i,exclusive[i]);
        }
        finalRead.close();
    }
};
