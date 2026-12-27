#pragma once

// Trivial elements only. A backend ERROR releases these buffers through
// the caller's memory context without relying on C++ stack unwinding.
template<class T> struct Items {
    T *v;
    int n,cap;
    void add(T x) {
        if (n==cap) {
            if (cap>int(MaxAllocSize/sizeof(T)/2)) elog(ERROR,"pgadj: mutation too large");
            cap=cap ? 2*cap : 8;
            v=(T*)(v ? repalloc(v,sizeof(T)*cap) : palloc(sizeof(T)*cap));
        }
        v[n++]=x;
    }
    template<class F> void sort(F cmp) { if (n>1) std::sort(v,v+n,cmp); }
};

struct Arc {
    int64 peer,edge;
    int type() const { return int(uint64(peer)>>STORE_SHIFT); }
    int64 handle() const { return edge<0 ? -edge : edge; }
    int section(int64 x) const { return peerRef(peer)==x ? 1 : edge>0 ? 0 : 2; }
    int64 rank(int64 x) const { return (int64(section(x))<<STORE_SHIFT) | (uint64(peer)&TID_MASK); }
    bool precedes(int64 x, Arc other) const {
        int64 a=rank(x),b=other.rank(x);
        return a!=b ? a<b : handle()<other.handle();
    }
};
using Arcs=Items<Arc>;

static Arc arcAt(const DenseBlock &b,int i)
{
    return {b.a(i),b.b(i)};
}
static void addPair(DenseBlock &b,Arc a)
{
    if (b.size()>=PAIRS) elog(ERROR,"pgadj: oversized Dense page");
    int i=DHEAD+2*b.size();
    b.w[i]=a.peer;
    b.w[i+1]=a.edge;
    ++b.w[3];
}

struct DenseWriter {
    Reader *reader;
    int64 x;
    struct Fence { Arc high; int64 ref; };
    DenseBlock image(int tag,int type,int slot=0) {
        DenseBlock b={};
        b.w[0]=tag;
        b.w[1]=x;
        b.w[2]=type;
        b.w[4]=slot;
        return b;
    }
    int64 put(const DenseBlock &b,int64 ref=0) { return storeBlock(b,ref,reader->snapshot); }
    void retire(int64 ref) { retireStore(x,ref,reader->snapshot); }
    DenseBlock get(int64 ref) {
        DenseBlock b;
        b.read(*reader,ref,x);
        return b;
    }
    void count(DenseBlock &head,Arc a,int delta=1) {
        int idx=a.section(x);
        head.w[idx==1 ? 7 : idx==0 ? 5 : 6]+=delta;
    }
    Fence page(int typ,int slot,bool leaf,Fence *v,int n,int64 ref=0) {
        if (!n || n>(leaf ? PAIRS : FANOUT)) elog(ERROR,"pgadj: invalid local page length");
        DenseBlock b=image(leaf ? LEAF : INTERNAL,typ,slot);
        int j=DHEAD;
        for (int i=0;i<n;i++) {
            b.w[j++]=v[i].high.peer;
            b.w[j++]=v[i].high.edge;
            if (!leaf) b.w[j++]=v[i].ref;
        }
        b.w[3]=n;
        return {v[n-1].high,put(b,ref)};
    }
    // On an ordinary insertion only the leaf and changed fences are written.
    // A split returns two inclusive upper bounds to the parent.
    int appendPage(int64 ref,int typ,int slot,Arc a,Fence *out,int depth=0) {
        if (depth>=12) elog(ERROR,"pgadj: tree depth exceeded");
        auto b=get(ref);
        if (b.type()!=typ || b.w[4]!=slot || (b.tag()!=LEAF && b.tag()!=INTERNAL))
            elog(ERROR,"pgadj: invalid local tree path");
        bool leaf=b.tag()==LEAF;
        Fence items[PAIRS+1];
        int n=b.size(),pos=0;
        for (int i=0;i<n;i++) {
            int off=DHEAD+(leaf ? 2 : 3)*i;
            items[i]={{b.w[off],b.w[off+1]},leaf ? 0 : b.child(i)};
            if (items[i].high.precedes(x,a)) ++pos;
        }
        if (leaf) {
            if (pos<n && items[pos].high.edge==a.edge) elog(ERROR,"pgadj: duplicate edge reference");
            for (int i=n;i>pos;i--) items[i]=items[i-1];
            items[pos]={a,0};
            ++n;
        } else {
            if (pos==n) --pos;
            Fence child[2];
            auto old=items[pos];
            int k=appendPage(old.ref,typ,slot,a,child,depth+1);
            if (k==1 && old.high.peer==child[0].high.peer && old.high.edge==child[0].high.edge) {
                out[0]={items[n-1].high,ref};
                return 1;
            }
            if (k==2) {
                for (int i=n;i>pos+1;i--) items[i]=items[i-1];
                items[pos+1]=child[1];
                ++n;
            }
            items[pos]=child[0];
        }
        bool split=n>(leaf ? PAIRS : FANOUT);
        int mid=split ? n/2 : n;
        out[0]=page(typ,slot,leaf,items,mid,ref);
        if (split) out[1]=page(typ,slot,leaf,items+mid,n-mid);
        return split ? 2 : 1;
    }
    void appendTree(int64 ref,DenseBlock &head,Arc a) {
        Fence child[2];
        int typ=head.type(),slot=int(head.w[4]);
        if (appendPage(head.w[DHEAD],typ,slot,a,child)==2)
            head.w[DHEAD]=page(typ,slot,false,child,2).ref;
        ++head.w[3];
        count(head,a);
        put(head,ref);
    }
    // Pack a newly split shard or coalesce many changes addressed to the
    // same shard. Never re-read pages already written by this statement.
    int64 shard(int typ,int slot,Arcs arcs,int64 ref=0) {
        bool tree=arcs.n>PAIRS;
        auto b=image(tree ? TREE : SHARD,typ,slot);
        for (int i=0;i<arcs.n;i++) {
            count(b,arcs.v[i]);
            if (!tree) addPair(b,arcs.v[i]);
        }
        if (tree) {
            arcs.sort([&](Arc a,Arc c){ return a.precedes(x,c); });
            b.w[3]=arcs.n;
            Items<Fence> level={};
            for (int i=0;i<arcs.n;i++) level.add({arcs.v[i],0});
            for (int depth=0;level.n>1;depth++) {
                if (depth>=12) elog(ERROR,"pgadj: excessive local tree height");
                int width=depth ? FANOUT : PAIRS;
                int pages=(level.n+width-1)/width;
                int off=0;
                for (int i=0;i<pages;i++) {
                    int length=(level.n-off+pages-i-1)/(pages-i);
                    level.v[i]=page(typ,slot,!depth,level.v+off,length);
                    off+=length;
                }
                level.n=pages;
            }
            b.w[DHEAD]=level.v[0].ref;
        }
        return put(b,ref);
    }
    Arcs collect(int64 ref,int typ,int slot,bool dropChildren) {
        DenseCursor c(*reader,x,DenseCursor::ARCS);
        c.scanShard(ref,typ,slot);
        Arcs out={};
        for (int i=0;i<c.used;i+=2)
            out.add({DatumGetInt64(c.values[i]),DatumGetInt64(c.values[i+1])});
        if (dropChildren) {
            DenseCursor pages(*reader,x,DenseCursor::REFS);
            pages.scanShard(ref,typ,slot);
            for (int i=1;i<pages.used;i++) retire(DatumGetInt64(pages.values[i]));
        }
        return out;
    }
};
