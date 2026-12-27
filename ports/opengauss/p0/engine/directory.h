#pragma once

struct Directory : DenseWriter {
    Arcs entries;
    Items<int64> pages;
    int floor;
    void load(int64 root,int minShards) {
        floor=minShards;
        if (floor<1 || floor>64 || (floor&(floor-1))) elog(ERROR,"pgadj: invalid shard floor");
        if (!root) return;
        DenseCursor scan(*reader,x,DenseCursor::DIRECTORY);
        scan.visit(root);
        for (int i=0;i<scan.used;i+=2)
            entries.add({DatumGetInt64(scan.values[i]),DatumGetInt64(scan.values[i+1])});
        DenseCursor old(*reader,x,DenseCursor::PAGES);
        old.visit(root);
        for (int i=0;i<old.used;i++) pages.add(DatumGetInt64(old.values[i]));
    }
    void releasePages() {
        for (int i=0;i<pages.n;i++) retire(pages.v[i]);
    }
    int64 build() {
        if (!entries.n) return 0;
        if (entries.n==1 && !entries.v[0].edge)
            return (int64(Dense)<<STORE_SHIFT) | (uint64(entries.v[0].peer)&TID_MASK);
        entries.sort([](Arc a,Arc b) {
            return a.type()==b.type() ? a.handle()<b.handle() : a.type()<b.type();
        });
        Arcs level=entries;
        for (int depth=0;depth<7;depth++) {
            Arcs upper={};
            for (int i=0;i<level.n;) {
                int j=Min(i+PAIRS,level.n);
                if (!depth && j<level.n)
                    while (j>i && level.v[j-1].type()==level.v[j].type()) --j;
                if (j==i) elog(ERROR,"pgadj: oversized compact type");
                auto b=image(depth ? BRANCH : DIR,0);
                for (;i<j;i++) addPair(b,level.v[i]);
                upper.add({b.key(b.size()-1),put(b)});
            }
            if (upper.n==1) return upper.v[0].edge;
            level=upper;
        }
        elog(ERROR,"pgadj: oversized directory");
        return 0;
    }
    void promoteType(int typ,Arcs all) {
        if (all.n<=8) {
            for (int j=0;j<all.n;j++) entries.add(all.v[j]);
            return;
        }
        int fanout=floor;
        while (fanout<BUCKETS && all.n>45*fanout) fanout*=2;
        auto b=image(GROUP,typ);
        b.w[3]=fanout;
        Arcs parts[BUCKETS]={};
        for (int j=0;j<all.n;j++) parts[edgeBucket(all.v[j].handle())%fanout].add(all.v[j]);
        for (int j=0;j<fanout;j++) b.w[DHEAD+j]=shard(typ,j,parts[j]);
        for (int j=fanout;j<BUCKETS;j++) b.w[DHEAD+j]=b.shard(j%fanout);
        entries.add({int64((uint64(typ)<<48) | (uint64(put(b))&TID_MASK)),0});
    }
    void promote(Arcs &sparse) {
        // A type has exactly one representation. Move the largest complete
        // types first, resolving equal frequencies by ascending type code.
        while (sparse.n>62) {
            int best=-1,amount=0;
            for (int i=0;i<sparse.n;i++) {
                int t=sparse.v[i].type(),n=0;
                for (int j=0;j<sparse.n;j++) if (sparse.v[j].type()==t) ++n;
                if (n>amount || (n==amount && t<best)) { best=t; amount=n; }
            }
            Arcs moved={};
            int left=0;
            for (int j=0;j<sparse.n;j++) {
                if (sparse.v[j].type()==best) moved.add(sparse.v[j]);
                else sparse.v[left++]=sparse.v[j];
            }
            sparse.n=left;
            promoteType(best,moved);
        }
    }
    // Split one aliased prefix. Other physical shards keep their addresses.
    void split(int64 grp,int64 ref,Arcs all) {
        auto g=get(grp);
        int start=0;
        while (start<BUCKETS && g.shard(start)!=ref) ++start;
        int stride=1;
        while (start+stride<BUCKETS && g.shard(start+stride)!=ref) ++stride;
        if (g.tag()!=GROUP || start+stride>=BUCKETS || start>=stride || (stride&(stride-1)))
            elog(ERROR,"pgadj: invalid split directory");
        Arcs a={},b={};
        for (int i=0;i<all.n;i++) {
            int k=edgeBucket(all.v[i].handle());
            if (g.shard(k)!=ref) elog(ERROR,"pgadj: wrong bucket for split");
            ((k&stride) ? b : a).add(all.v[i]);
        }
        shard(g.type(),start,a,ref);
        int64 other=shard(g.type(),start+stride,b);
        for (int j=start+stride;j<BUCKETS;j+=2*stride) g.w[DHEAD+j]=other;
        ++g.w[3];
        put(g,grp);
    }
    int merge(int64 grp) {
        auto g=get(grp);
        if (g.tag()!=GROUP) elog(ERROR,"pgadj: bad group");
        int changed=0;
        Arcs parts[BUCKETS]={};
        bool dirty[BUCKETS]={};
        for (int step=64;step>floor;step/=2) {
            for (int a=0;a<step/2;a++) {
                int b=a+step/2;
                auto l=g.shard(a),r=g.shard(b);
                if (l==r || !g.first(a) || !g.first(b)) continue;
                bool siblings=true;
                for (int j=step;j<64;j+=step)
                    if (g.shard(a+j)!=l || g.shard(b+j)!=r) siblings=false;
                if (!siblings) continue;
                if (!dirty[a] && get(l).tag()!=SHARD) continue;
                if (!dirty[b] && get(r).tag()!=SHARD) continue;
                if (!dirty[a]) parts[a]=collect(l,g.type(),a,false);
                if (!dirty[b]) parts[b]=collect(r,g.type(),b,false);
                if (parts[a].n+parts[b].n>40) continue;
                for (int i=0;i<parts[b].n;i++) parts[a].add(parts[b].v[i]);
                dirty[a]=true;
                dirty[b]=false;
                for (int i=b;i<64;i+=step) g.w[DHEAD+i]=l;
                --g.w[3];
                retire(r);
                ++changed;
            }
        }
        for (int i=0;i<64;i++) if (dirty[i]) shard(g.type(),i,parts[i],g.shard(i));
        if (changed) put(g,grp);
        return changed;
    }
    int maintain(Arcs &sparse,bool &replace) {
        Arcs prior=entries;
        entries={};
        int changed=0;
        for (int i=0;i<prior.n;) {
            int start=i,t=prior.v[i].type();
            while (i<prior.n && prior.v[i].type()==t) ++i;
            int64 grp=prior.v[start].edge ? 0 :
                ((int64(Dense)<<STORE_SHIFT) | (uint64(prior.v[start].peer)&TID_MASK));
            int64 count=i-start;
            if (grp) {
                DenseCursor degrees(*reader,x,DenseCursor::COUNTS,t);
                degrees.visit(grp);
                count=degrees.counts[0]+degrees.counts[1]+degrees.counts[2];
            }
            if (!count || (count<=24 && sparse.n+count<=62)) {
                if (grp) {
                    DenseCursor arcs(*reader,x,DenseCursor::ARCS,t);
                    arcs.visit(grp);
                    for (int j=0;j<arcs.used;j+=2)
                        sparse.add({DatumGetInt64(arcs.values[j]),DatumGetInt64(arcs.values[j+1])});
                    DenseCursor old(*reader,x,DenseCursor::REFS,t);
                    old.visit(grp);
                    for (int j=0;j<old.used;j++) retire(DatumGetInt64(old.values[j]));
                } else for (int j=start;j<i;j++) sparse.add(prior.v[j]);
                replace=true;
                ++changed;
            } else {
                if (grp) changed+=merge(grp);
                for (int j=start;j<i;j++) entries.add(prior.v[j]);
            }
        }
        return changed;
    }
};
