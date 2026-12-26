/* Frozen-generation bulk loader. Leaves precede their parents. Only the
 * private build relies on contiguous allocations. Reads follow keys/links. */
#include "rxd.h"
#include "access/generic_xlog.h"

#define PAYLOAD(p) ((char *)(p)+GRAPH_HEADER_BYTES)
#define BODY (BLCKSZ-GRAPH_HEADER_BYTES)
#define RAW_LEVEL(h) g32((char *)(h)->reserved+4)
#define LEVEL(h) (RAW_LEVEL(h)&~SHORT_LEAF)
#define IS_SHORT(h) (RAW_LEVEL(h)==SHORT_LEAF)
#define NEXT(h) g32((char *)(h)->reserved)
/* Only versioned branches may be allocated out of physical order. */
#define VERSION_BRANCH (-1)

static unsigned
part(uint64 n,unsigned pages,unsigned i)
{
    return n/pages+(i<n%pages);
}

/* Fill a new, unreachable page. Caller has the fresh relation locked.
 * New sibling links can name the next page before it is initialized. */
static BlockNumber
emit_reserved(Pool *ds,int kind,uint64 vid,unsigned tag,unsigned count,
     unsigned level,BlockNumber next,const char *bytes,unsigned len)
{
    BlockNumber blk;
    Buffer b;
    Page p;
    GenericXLogState *wal;
    if(!len || len>BODY) GUARD_ERROR("invalid Dense page size");
    blk=0;
    if(ds->live && (kind==DDIR_ROOT || kind==DDIR_LEAF || kind==VERSION_BRANCH)){
        if(kind==VERSION_BRANCH) kind=DINTERNAL_PAGE;
        blk=take_aux(ds,kind,0,NULL);
    }
    if(blk){
        GraphHeader *h;
        b=pool_get(ds,blk,BUFFER_LOCK_EXCLUSIVE);
        if(header(BufferGetPage(b))->kind!=kind) GUARD_ERROR("invalid recycled branch");
        wal=GenericXLogStart(ds->r);
        p=GenericXLogRegisterBuffer(wal,b,GENERIC_XLOG_FULL_IMAGE);
        h=header(p);
        h->count=count;h->owner=tag;h->nentries=vid;
        s32((char *)h->reserved,next);
        s32((char *)h->reserved+4,level);
        memcpy(PAYLOAD(p),bytes,len);
        memset(PAYLOAD(p)+len,0,BODY-len);
        GenericXLogFinish(wal);
        UnlockReleaseBuffer(b);
        return blk;
    }
    blk=pool_add(ds,kind,count,tag,vid);
    b=ReadBuffer(ds->r,blk);
    wal=GenericXLogStart(ds->r);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    s32((char *)header(p)->reserved,next);
    s32((char *)header(p)->reserved+4,level);
    memcpy(PAYLOAD(p),bytes,len);
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    return blk;
}

/* Single-page copy-on-write edits release the allocator before
 * publishing the directory or touching the other endpoint. */
static BlockNumber
emit(Pool *ds,int kind,uint64 vid,unsigned tag,unsigned count,
     unsigned level,BlockNumber next,const char *bytes,unsigned len)
{
    BlockNumber blk;
    pool_reserve_begin(ds);
    blk=emit_reserved(ds,kind,vid,tag,count,level,next,bytes,len);
    pool_reserve_end(ds);
    return blk;
}

static Buffer
group_page(Pool *ds,BlockNumber blk,uint64 vid,unsigned td)
{
    Buffer b=pool_get(ds,blk,BUFFER_LOCK_SHARE);
    GraphHeader *h=header(BufferGetPage(b));
    if((h->kind!=DINTERNAL_PAGE && h->kind!=DLEAF_PAGE) ||
       h->nentries!=vid || h->owner!=td) GUARD_ERROR("wrong Dense owner or direction");
    return b;
}

/* One complete inclusive maximum per branch. The type_dir field in the
 * packed key repeats the page's group, followed by child and zero padding. */
static void
upper(Pool *ds,BlockNumber child,uint64 vid,unsigned td,unsigned level,char *out)
{
    Buffer b=group_page(ds,child,vid,td);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    unsigned width=layouts[h->flags].edge_width;
    if(LEVEL(h)!=level) GUARD_ERROR("unexpected child height");
    /* Separators remain key-only regardless of the child leaf payload. */
    if(IS_SHORT(h)){
        Adj a;
        short_unpack(PAYLOAD(p)+(h->count-1)*8,td,h->marker,&a);
        adj_pack(out,h,&a);
    }else memcpy(out,PAYLOAD(p)+(h->count-1)*(level ? width+8 : width),width);
    s32(out+width,child);
    s32(out+width+4,0);
    UnlockReleaseBuffer(b);
}

DenseGroup
dense_build(Pool *ds,uint64 vid,unsigned td,Run *run,uint64 n,int fill,bool packed)
{
    unsigned l=ds->meta.flags,w=layouts[l].edge_width;
    unsigned key=packed?8:w,stride=key+(covered(&ds->meta,td)?8:0);
    unsigned cap=BODY/stride,goal=cap*fill/100;
    /* Balance the tail without producing an under-half-full non-root
     * leaf when the requested target is low and there are few pages. */
    uint64 np=n<=cap ? 1 : Min(1+(n-1)/goal,n/(cap/2));
    unsigned pages,i,j,level=0;
    char payload[BODY];
    BlockNumber first;
    DenseGroup g={td,0,0,0,n};
    /* A full tree relies on consecutive blocks at each level. */
    pool_reserve_begin(ds);
    if(!n || np>MaxBlockNumber-ds->meta.count) GUARD_ERROR("Dense relation capacity exceeded");
    pages=np;
    g.first=first=ds->meta.count+1;
    g.last=first+pages-1;
    for(i=0;i<pages;i++){
        unsigned k=part(n,pages,i);
        CHECK_FOR_INTERRUPTS();
        for(j=0;j<k;j++){
            Adj a;
            run_take(run,&a,1);
            if(a.td!=td) GUARD_ERROR("misrouted Dense group");
            if(packed) short_pack(payload+j*key,&a);
            else adj_pack(payload+j*key,&ds->meta,&a);
            if(stride>key) memcpy(payload+k*key+j*8,&a.prop,8);
        }
        if(emit_reserved(ds,DLEAF_PAGE,vid,td,k,packed ? SHORT_LEAF : 0,i+1<pages ? first+i+1 : 0,payload,k*stride)!=first+i)
            GUARD_ERROR("interleaved leaf build");
    }
    while(pages>1){
        unsigned parents=1+(pages-1)/BRANCH_CAP(l);
        BlockNumber cursor=first;
        first=ds->meta.count+1;
        for(i=0;i<parents;i++){
            unsigned k=part(pages,parents,i);
            CHECK_FOR_INTERRUPTS();
            for(j=0;j<k;j++) upper(ds,cursor++,vid,td,level,payload+j*(w+8));
            emit_reserved(ds,DINTERNAL_PAGE,vid,td,k,level+1,0,payload,k*(w+8));
        }
        pages=parents;
        level++;
    }
    g.root=first;
    pool_reserve_end(ds);
    return g;
}

/* One frozen leaf, two independently sorted key/value runs. Reserved[0:4]
 * gives the OUT length. The caller checked that both groups fit, have
 * the same key width and are the only Dense type of this owner. */
void
dense_pair(Pool *ds,uint64 vid,unsigned td,Run *run,unsigned out,unsigned in,
           bool packed,DenseGroup *groups)
{
    char data[BODY];
    unsigned key=packed ? 8 : layouts[ds->meta.flags].edge_width;
    unsigned stride=key+(covered(&ds->meta,td)?8:0);
    unsigned d,i,pos=0;
    BlockNumber blk;
    if(!out || !in || (td&1) || out+in>BODY/stride) GUARD_ERROR("bad Dense pair size");
    for(d=0;d<2;d++){
        unsigned n=d ? in : out;
        for(i=0;i<n;i++){
            Adj a;
            run_take(run,&a,1);
            if(a.td!=td+d) GUARD_ERROR("misrouted Dense pair");
            if(packed) short_pack(data+pos+key*i,&a);
            else adj_pack(data+pos+key*i,&ds->meta,&a);
            if(stride>key) memcpy(data+pos+key*n+8*i,&a.prop,8);
        }
        pos+=n*stride;
    }
    blk=emit(ds,DPAIR_PAGE,vid,td,out+in,packed ? SHORT_LEAF : 0,out,data,pos);
    groups[0]=(DenseGroup){td,blk,blk,blk,out};
    groups[1]=(DenseGroup){td+1,blk,blk,blk,in};
}

/* Consume a shared leaf with one pin. Stream owns all scratch memory.
 * No page address escapes. Raw packed and scalar consumers stay separate. */
void
dense_local(Stream *s,BlockNumber block,unsigned expected,int dir,bool pair)
{
    Buffer b=pool_get(s->ds,block,BUFFER_LOCK_SHARE);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    bool dual=h->kind==DPAIR_PAGE;
    unsigned td=h->owner,cut=dual ? NEXT(h) : h->count;
    unsigned key=IS_SHORT(h)?8:layouts[h->flags].edge_width;
    unsigned stride=key+(covered(h,td)?8:0),i,off=0;
    if(h->nentries!=s->vid || td!=expected ||
       (!dual && (pair || h->kind!=DLEAF_PAGE || NEXT(h))) ||
       !cut || (dual && (cut>=h->count || (td&1))) ||
       h->count>BODY/stride || h->count>lengthof(s->cursor.page))
        GUARD_ERROR("wrong Dense local owner or bounds");
    if(pair && (s->groups[0].count!=cut || s->groups[1].count!=h->count-cut ||
                s->groups[1].td!=td+1))
        GUARD_ERROR("wrong Dense pair directory");
    s->direct_leaf=s->stats->key_batches && IS_SHORT(h);
    s->preloaded=true;
    s->stats->leaves++;
    for(i=0;i<(dual?2U:1U);i++){
        unsigned n=i ? h->count-cut : cut;
        const char *q=PAYLOAD(p)+(i ? stride*cut : 0),*values=NULL;
        s->local[i]=(DenseGroup){td+i,block,block,block,n};
        if(dir!=2 && ((td+i)&1)!=(unsigned)dir) continue;
        if(s->stats->project && stride>key){
            values=q+key*n;
            s->stats->property_decodes+=n;
        }
        if(s->direct_leaf) memcpy(s->cursor.words+off,q,8*n);
        else if(IS_SHORT(h)) short_group(q,h->marker,td+i,n,values,s->cursor.page+off);
        else adj_unpack_group(q,h->flags,h->marker,td+i,n,values,s->cursor.page+off);
        if(IS_SHORT(h)) s->stats->packed_keys+=n;
        off+=n;
    }
    UnlockReleaseBuffer(b);
    if(pair) pfree(s->groups);
    s->groups=s->local;
    s->ng=dual?2:1;
}

static void
write_entry(char *d,DenseGroup *g)
{
    s32(d,g->td);
    s32(d+4,g->root);
    s32(d+8,g->first);
    s32(d+12,g->last);
    s64(d+16,g->count);
}

GraphRef
directory_write(Pool *ds,uint64 vid,DenseGroup *groups,unsigned n)
{
    char payload[BODY]={0},root[BODY];
    unsigned i,j,pages,pos=0;
    if(!n || n>65534) GUARD_ERROR("invalid Dense directory size");
    if(n<=XD_DIR_MAX){
        s64(payload,vid);
        s16(payload+10,n);
        s16(payload+12,n);
        s16(payload+14,16+24*n);
        for(i=0;i<n;i++) write_entry(payload+16+24*i,&groups[i]);
        return pool_write(ds,payload,16+24*n);
    }
    pages=1+(n-1)/DIR_CAP;
    for(i=0;i<pages;i++){
        unsigned k=part(n,pages,i);
        for(j=0;j<k;j++) write_entry(payload+24*j,&groups[pos++]);
        s32(root+8*i,groups[pos-1].td);
        s32(root+8*i+4,emit(ds,DDIR_LEAF,vid,1,k,0,0,payload,24*k));
    }
    return (GraphRef){emit(ds,DDIR_ROOT,vid,1,pages,0,0,root,pages*8),0,1};
}

static unsigned
lower(const char *data,unsigned n,unsigned width,unsigned key)
{
    unsigned lo=0;
    while(lo<n){
        unsigned m=lo+(n-lo)/2;
        if(g32(data+width*m)<key) lo=m+1;
        else n=m;
    }
    return lo;
}

static void
entries(Pool *ds,const char *data,unsigned n,unsigned prev,unsigned high,
        int type,DenseGroup *out,unsigned *used)
{
    unsigned i=type ? lower(data,n,24,2*type) : 0;
    if(!n || g32(data)<=prev || g32(data+(n-1)*24)!=high)
        GUARD_ERROR("directory key range mismatch");
    if(i) prev=g32(data+24*(i-1));
    for(;i<n;i++){
        const char *d=data+i*24;
        DenseGroup g={g32(d),g32(d+4),g32(d+8),g32(d+12),g64(d+16)};
        /* first == 0 names a versioned root whose children form
         * the immutable scan order. The old sibling links are private
         * to their original snapshots. */
        if(g.td<=prev || g.td<2 || g.td>65535 || !g.count || !g.last ||
           g.first>g.last || g.last>ds->meta.count || !g.root || g.root>ds->meta.count ||
           (g.first ? (g.first==g.last ? g.root!=g.first : g.root<=g.last) : g.root==g.last) ||
           g.count>(uint64)(g.first?g.last-g.first+1:ds->meta.count)*SHORT_CAP)
            GUARD_ERROR("invalid Dense directory entry");
        prev=g.td;
        if(type && (g.td>>1)!=type) break;
        if(*used>=(type ? 2 : 65534)) GUARD_ERROR("too many Dense directions");
        out[(*used)++]=g;
    }
}

/* For an exact type, the two directions may straddle a directory leaf.
 * Only descend into ranges intersecting [2*type,2*type+1]. */
DenseGroup *
directory_read(Pool *ds,uint64 vid,GraphRef ref,int type,unsigned *used,Stats *stats)
{
    char data[BODY];
    Buffer b=pool_get(ds,ref.block,BUFFER_LOCK_SHARE);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    unsigned n=h->count,i,prev=0;
    bool small=h->kind==DDIR_PAGE;
    DenseGroup *out;
    stats->directories++;
    *used=0;
    if(small){
        const char *s;
        if(ref.slot>=h->owner || !(h->nentries&(UINT64CONST(1)<<ref.slot)) || !ref.gen)
            GUARD_ERROR("invalid Dense directory slot");
        s=PAYLOAD(p)+ref.slot*h->count;
        n=g16(s+10);
        if(g64(s)!=vid || g16(s+8)!=ref.gen || !n || n!=g16(s+12) ||
           g16(s+14)!=16+24*n || 16+24*n>h->count || pool_width(16+24*n)!=h->count)
            GUARD_ERROR("invalid Dense slot owner, generation or length");
        memcpy(data,s+16,n*24);
    }else{
        if(h->kind!=DDIR_ROOT || h->nentries!=vid || ref.slot || h->owner!=ref.gen ||
           n>(65534+DIR_CAP-1)/DIR_CAP) GUARD_ERROR("invalid large directory root");
        memcpy(data,PAYLOAD(p),8*n);
    }
    UnlockReleaseBuffer(b);
    out=palloc(sizeof(*out)*(type ? 2 : small ? n : Min(65534,n*DIR_CAP)));
    if(small){
        entries(ds,data,n,0,g32(data+(n-1)*24),type,out,used);
        return out;
    }
    for(i=0;i<n;i++){
        unsigned high=g32(data+8*i),child=g32(data+8*i+4);
        if(high<=prev || high>65535 || !child || child==ref.block || child>ds->meta.count)
            GUARD_ERROR("invalid directory child or upper bound");
        prev=high;
    }
    i=type ? lower(data,n,8,2*type) : 0;
    prev=i ? g32(data+8*(i-1)) : 0;
    for(;i<n && (!type || prev<(unsigned)type*2+1);i++){
        unsigned high=g32(data+i*8);
        b=pool_get(ds,g32(data+i*8+4),BUFFER_LOCK_SHARE);
        p=BufferGetPage(b);
        h=header(p);
        stats->directories++;
        if(h->kind!=DDIR_LEAF || h->nentries!=vid || h->owner!=ref.gen ||
           (n>1 && h->count<DIR_CAP/2)) GUARD_ERROR("invalid directory leaf");
        entries(ds,PAYLOAD(p),h->count,prev,high,type,out,used);
        UnlockReleaseBuffer(b);
        prev=high;
    }
    return out;
}

typedef struct Verify {
    DenseGroup *g;
    uint64 vid,seen;
    BlockNumber next;
    Adj last;
} Verify;

/* Independently walk every root child, compare full separators with the
 * child's last edge and check the sibling chain against that traversal. */
static unsigned
verify_page(Pool *ds,Verify *v,BlockNumber blk,int level)
{
    char payload[BODY];
    Buffer b=group_page(ds,blk,v->vid,v->g->td);
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    bool packed=IS_SHORT(h);
    unsigned depth=LEVEL(h),w=packed ? 8 : layouts[h->flags].edge_width,i,n=h->count;
    BlockNumber next=NEXT(h);
    if(!v->g->first && level<0 && depth==0)
        GUARD_ERROR("invalid copied root height");
    if(level>=0 && (level!=depth || (v->g->first && n<(depth ? BRANCH_CAP(h->flags) : packed ? SHORT_CAP : GROUP_CAP(h,h->owner))/2)))
        GUARD_ERROR("invalid Dense child depth or occupancy");
    memcpy(payload,PAYLOAD(p),n*(w+(depth ? 8 : 0)));
    UnlockReleaseBuffer(b);
    CHECK_FOR_INTERRUPTS();
    for(i=0;i<n;i++){
        Adj a;
        const char *q=payload+i*(w+(depth ? 8 : 0));
        if(packed) short_unpack(q,v->g->td,ds->meta.marker,&a);
        else adj_unpack(q,ds->meta.flags,ds->meta.marker,&a);
        if(a.td!=v->g->td) GUARD_ERROR("Dense verification group mismatch");
        if(depth){
            BlockNumber child=g32(q+w);
            if(!child || child>ds->meta.count || child==blk ||
               (v->g->first && child>=blk) || g32(q+w+4)) GUARD_ERROR("invalid Dense child");
            verify_page(ds,v,child,depth-1);
            if(adj_cmp(&a,&v->last)) GUARD_ERROR("Dense branch key differs from child");
        }else{
            if((v->seen && adj_cmp(&v->last,&a)>=0) || ++v->seen>v->g->count)
                GUARD_ERROR("unordered Dense leaf or excess keys");
            v->last=a;
        }
    }
    if(!depth && !v->g->first){
        if((v->seen==v->g->count)!=(blk==v->g->last)) GUARD_ERROR("wrong copied tail");
    }else if(!depth){
        if(blk!=v->next || ((blk==v->g->last)!=(next==0)))
            GUARD_ERROR("leaf chain and root traversal disagree");
        v->next=next;
    }
    return depth;
}

unsigned
dense_verify(Pool *ds,uint64 vid,DenseGroup *g)
{
    Verify v={.g=g,.vid=vid,.next=g->first};
    unsigned level=verify_page(ds,&v,g->root,-1);
    if(v.next || v.seen!=g->count) GUARD_ERROR("Dense physical count or last leaf mismatch");
    return level+1;
}

static BlockNumber copied_next(Stream *s);

static void
load_leaf(Stream *s,Buffer b)
{
    DenseCursor *c=&s->cursor;
    Page p=BufferGetPage(b);
    GraphHeader *h=header(p);
    unsigned l=h->flags;
    if(h->kind!=DLEAF_PAGE ||
       (c->group.first ? (h->block<c->group.first || h->block>c->group.last ||
         ((h->block==c->group.last)!=(NEXT(h)==0)) || NEXT(h)>c->group.last)
         : (!c->depth || c->next!=h->block)))
        GUARD_ERROR("bad Dense leaf or link");
    s->stats->leaves++;
    c->n=h->count;
    c->pos=0;
    if(c->group.first) c->next=NEXT(h);

    s->direct_leaf=s->stats->key_batches && IS_SHORT(h);
    if(s->direct_leaf){
        Adj first;
        memcpy(c->words,PAYLOAD(p),8*c->n);
        UnlockReleaseBuffer(b);
        if(!c->group.first) c->next=copied_next(s);
        /* Cross-page validation uses the same keys as the scalar cursor. */
        short_unpack((char *)c->words,c->group.td,s->ds->meta.marker,&first);
        if(c->has_prev && adj_cmp(&c->prev,&first)>=0) GUARD_ERROR("unordered packed siblings");
        short_unpack((char *)(c->words+c->n-1),c->group.td,s->ds->meta.marker,&c->prev);
        c->has_prev=true;
        s->stats->packed_keys+=c->n;
        return;
    }
    {
        const char *props=NULL;
        if(s->stats->project && covered(h,h->owner)){
            props=PAYLOAD(p)+c->n*(IS_SHORT(h)?8:layouts[l].edge_width);
            s->stats->property_decodes+=c->n;
        }
        if(IS_SHORT(h)){
            short_group(PAYLOAD(p),h->marker,c->group.td,c->n,props,c->page);
            s->stats->packed_keys+=c->n;
        }else adj_unpack_group(PAYLOAD(p),l,h->marker,c->group.td,c->n,props,c->page);
    }
    UnlockReleaseBuffer(b);
    if(!c->group.first) c->next=copied_next(s);
    if(c->has_prev && adj_cmp(&c->prev,c->page)>=0) GUARD_ERROR("Dense sibling order mismatch");
    c->has_prev=true;
    c->prev=c->page[c->n-1];
}

/* Both seek and sequential iteration bind to exactly one root from
 * slot_history. No pin survives this function. */
static BlockNumber
copied_descend(Stream *s,BlockNumber blk,unsigned d,unsigned start,uint64 target)
{
    DenseCursor *c=&s->cursor;
    for(;;){
        Buffer b=group_page(s->ds,blk,s->vid,c->group.td);
        Page p=BufferGetPage(b);
        GraphHeader *h=header(p);
        unsigned w=layouts[h->flags].edge_width,n=h->count;
        unsigned lo=start,hi=n;
        const char *q;
        BlockNumber child;
        if(!d) c->depth=LEVEL(h);
        if(h->kind!=DINTERNAL_PAGE || d>=lengthof(c->parent) ||
           LEVEL(h)+d!=c->depth || start>=n)
            GUARD_ERROR("bad Dense branch path");
        if(target){
            while(lo<hi){
                Adj a;
                unsigned mid=lo+(hi-lo)/2;
                adj_unpack(PAYLOAD(p)+mid*(w+8),h->flags,h->marker,&a);
                if(a.neighbor<target) lo=mid+1; else hi=mid;
            }
            if(lo==n){UnlockReleaseBuffer(b);return 0;}
        }
        c->parent[d]=blk;
        c->nchild[d]=n;
        c->pos_in_parent[d]=lo;
        q=PAYLOAD(p)+lo*(w+8);
        child=g32(q+w);
        if(!child || child>s->ds->meta.count || child==blk || g32(q+w+4)) GUARD_ERROR("bad Dense branch child");
        s->stats->branches++;
        UnlockReleaseBuffer(b);
        if(++d==c->depth) return child;
        blk=child;
        start=0;
    }
}

static BlockNumber
copied_start(Stream *s,uint64 target)
{
    return copied_descend(s,s->cursor.group.root,0,0,target);
}

static BlockNumber
copied_next(Stream *s)
{
    DenseCursor *c=&s->cursor;
    for(int d=(int)c->depth-1;d>=0;d--){
        unsigned next=c->pos_in_parent[d]+1;
        if(next<c->nchild[d]) return copied_descend(s,c->parent[d],d,next,0);
    }
    if(c->next!=c->group.last) GUARD_ERROR("bad Dense final child");
    return 0;
}

/* lower_bound((neighbor,-infinity,-infinity)). Never use an arbitrary
 * equal-key branch: parallel edges can span many pages. */
static void
seek(Stream *s)
{
    DenseCursor *c=&s->cursor;
    BlockNumber blk=c->group.root;
    int level=-1;
    if(!c->group.first){
        c->next=blk=copied_start(s,s->goal);
        if(!blk){c->next=0;return;}
        level=0;
    }
    while(true){
        Buffer b=group_page(s->ds,blk,s->vid,c->group.td);
        Page p=BufferGetPage(b);
        GraphHeader *h=header(p);
        unsigned lo=0,hi=h->count,l=h->flags,w=layouts[l].edge_width;
        const char *q;
        if(level>=0 && LEVEL(h)!=level) GUARD_ERROR("wrong Dense tree height");
        if(h->kind==DLEAF_PAGE){
            load_leaf(s,b);
            while(lo<hi){
                unsigned mid=lo+(hi-lo)/2;
                if(c->page[mid].neighbor<s->goal) lo=mid+1; else hi=mid;
            }
            c->pos=lo;
            return;
        }
        s->stats->branches++;
        level=LEVEL(h)-1;
        while(lo<hi){
            unsigned mid=lo+(hi-lo)/2;
            Adj a;
            adj_unpack(PAYLOAD(p)+mid*(w+8),l,h->marker,&a);
            if(a.td!=c->group.td) GUARD_ERROR("invalid Dense branch group");
            if(a.neighbor<s->goal) lo=mid+1; else hi=mid;
        }
        if(lo==h->count){
            UnlockReleaseBuffer(b);
            c->next=0;
            return;
        }
        q=PAYLOAD(p)+lo*(w+8)+w;
        if(!g32(q) || g32(q)>=blk || g32(q+4)) GUARD_ERROR("bad Dense branch child");
        blk=g32(q);
        UnlockReleaseBuffer(b);
    }
}

void
stream_rewind(Stream *s,uint64 target)
{
    s->goal=target;
    s->si=s->di=0;
    s->started=false;
    if(target) s->stats->probes++;
}

/* Sequential BFS only. Return the next contiguous run in cursor order.
 * Both arrays are owned by this stream, never backed by a locked page.
 * The slice remains valid until the next cursor operation. For direct
 * topology runs, a positive length with NULL items names cursor.words
 * at raw_start, all for raw_td. Only BFS enables this contract. */
unsigned
stream_batch(Stream *s,const Adj **items)
{
    DenseCursor *c=&s->cursor;
    Assert(!s->goal);
    if(s->run_index<s->nruns){
        unsigned j=s->run_index++;
        s->raw_start=s->runs[j].first;
        s->raw_td=s->runs[j].td;
        *items=NULL;
        return s->runs[j].n;
    }
    for(;;){
        if(!s->started){
            unsigned first=s->si;
            if(s->di==s->ng) s->si=s->ns;
            else while(s->si<s->ns && s->sparse[s->si].td<s->groups[s->di].td)
                s->si++;
            if(s->si!=first){
                *items=s->sparse+first;
                return s->si-first;
            }
            if(s->di==s->ng) return 0;
            c->group=s->groups[s->di++];
            if(s->preloaded){
                unsigned offset=s->di==1 ? 0 : s->groups[0].count;
                *items=s->direct_leaf ? NULL : c->page+offset;
                s->raw_start=offset;
                s->raw_td=c->group.td;
                return c->group.count;
            }
            c->next=c->group.first?c->group.first:copied_start(s,0);
            c->seen=0;
            c->has_prev=false;
            s->started=true;
        }
        if(c->next){
            CHECK_FOR_INTERRUPTS();
            load_leaf(s,group_page(s->ds,c->next,s->vid,c->group.td));
            if(c->n>c->group.count-c->seen) GUARD_ERROR("invalid Dense physical count");
            c->seen+=c->n;
            if(s->direct_leaf){
                s->raw_start=0;
                s->raw_td=c->group.td;
                *items=NULL;
            }else *items=c->page;
            return c->n;
        }
        if(c->seen!=c->group.count) GUARD_ERROR("incomplete Dense chain");
        s->started=false;
    }
}

bool
stream_next(Stream *s,Adj *out)
{
    for(;;){
        DenseCursor *c=&s->cursor;
        if(!s->started){
            if(s->si<s->ns && (s->di==s->ng || s->sparse[s->si].td<s->groups[s->di].td)){
                *out=s->sparse[s->si++];
                if(!s->goal || out->neighbor==s->goal) return true;
                continue;
            }
            if(s->di>=s->ng) return false;
            c->group=s->groups[s->di++];
            c->n=c->pos=0;
            c->seen=0;
            c->has_prev=false;
            c->next=c->group.first;
            s->started=true;
            if(s->preloaded){
                unsigned lo=s->di==1 ? 0 : s->groups[0].count,hi=lo+c->group.count;
                c->n=hi;
                c->next=0;
                if(s->goal){
                    while(lo<hi){
                        unsigned mid=lo+(hi-lo)/2;
                        if(c->page[mid].neighbor<s->goal) lo=mid+1; else hi=mid;
                    }
                }
                c->pos=lo;
            }else if(s->goal) seek(s);
            else if(!c->group.first) c->next=copied_start(s,0);
        }
        if(c->pos==c->n){
            if(!c->next){
                if(!s->goal && c->seen!=c->group.count) GUARD_ERROR("incomplete Dense chain");
                s->started=false;
                continue;
            }
            CHECK_FOR_INTERRUPTS();
            load_leaf(s,group_page(s->ds,c->next,s->vid,c->group.td));
        }
        *out=c->page[c->pos++];
        if(++c->seen>c->group.count) GUARD_ERROR("invalid Dense physical count");
        if(!s->goal || out->neighbor==s->goal) return true;
        if(out->neighbor>s->goal) s->started=false;
    }
}

void
stream_free(Stream *s)
{
    if(s->groups && s->groups!=s->local) pfree(s->groups);
    s->groups=NULL;
}

#include "dense_edit.inc"

#ifdef PGADJ_TEST
/* Uncommitted disposable generations only. Target named, fixed fields. */
PG_FUNCTION_INFO_V1(pgadj_test_dense_fault);
Datum pgadj_test_dense_fault(PG_FUNCTION_ARGS)
{
    int fault=PG_GETARG_INT32(2);
    BlockNumber blk=PG_GETARG_INT32(1);
    Relation r;
    Buffer b;
    Page p;
    GraphHeader *h;
    GenericXLogState *wal;
    char *data;
    admin_only();
    r=open_part(PG_GETARG_OID(0),DENSE,AccessExclusiveLock);
    if(r->rd_createSubid==InvalidSubTransactionId || !blk || blk>=RelationGetNumberOfBlocks(r))
        GUARD_ERROR("Dense faults require an unpublished fixture");
    wal=GenericXLogStart(r);
    b=ReadBuffer(r,blk);
    LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
    p=GenericXLogRegisterBuffer(wal,b,0);
    h=header(p);
    data=PAYLOAD(p);
    if(!h->flags || h->flags>W64) GUARD_ERROR("invalid test page");
    switch(fault){
        case 1:s32((char *)h->reserved,blk);break;
        case 2:s32((char *)h->reserved,0);break;
        case 3:h->nentries++;break;
        case 4:h->owner++;break;
        case 5:s32(data+layouts[h->flags].edge_width,blk);break;
        case 6:data[layouts[h->flags].key_width]^=1;break;
        case 7:s32((char *)h->reserved+4,7);break;
        case 8:h->generation++;break;
        case 9:s32(data+4,blk);break;
        case 10:s32(data,0);break;
        case 11:s32(data+16+8,0);break;
        case 12:s32(data+16+12,0);break;
        case 13:s64(data+16+16,g64(data+16+16)+1);break;
        default:GUARD_ERROR("unknown Dense fault");
    }
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    relation_close(r,NoLock);
    PG_RETURN_VOID();
}
#endif
