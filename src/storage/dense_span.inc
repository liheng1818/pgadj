/* A batch crossing separators must replace all affected ranges under
 * one root. Collect only the branch separators, never the untouched
 * leaf payloads. Unchanged children keep their encoded upper keys. */
typedef struct SpanLeaf {
    BlockNumber block;
    Adj high;
    unsigned end;
    bool dirty;
} SpanLeaf;

typedef struct Span {
    Pool *pool;
    uint64 vid;
    unsigned td,w,n,cap,nb,bcap;
    SpanLeaf *leaf;
    BlockNumber *branch;
} Span;

static void
span_collect(Span *s,BlockNumber blk,unsigned expected)
{
    Pool *ds=s->pool;
    Buffer b=group_page(ds,blk,s->vid,s->td);
    GraphHeader *h=header(BufferGetPage(b));
    unsigned height=LEVEL(h),n=h->count,slot=s->w+8;
    char *data;
    if(h->kind!=DINTERNAL_PAGE || (expected && height!=expected) || !height || height>8)
        GUARD_ERROR("wrong branch height");
    data=palloc(n*slot);
    memcpy(data,PAYLOAD(BufferGetPage(b)),n*slot);
    UnlockReleaseBuffer(b);
    if(s->nb==s->bcap){
        s->bcap*=2;
        s->branch=repalloc_array(s->branch,BlockNumber,s->bcap);
    }
    s->branch[s->nb++]=blk;
    for(unsigned i=0;i<n;i++){
        char *q=data+slot*i;
        BlockNumber child=g32(q+s->w);
        if(!child || child==blk || child>ds->meta.count || g32(q+s->w+4))
            GUARD_ERROR("invalid span child");
        if(height>1) span_collect(s,child,height-1);
        else{
            SpanLeaf *l;
            if(s->n==s->cap){
                s->cap*=2;
                s->leaf=repalloc_array(s->leaf,SpanLeaf,s->cap);
            }
            l=&s->leaf[s->n];
            *l=(SpanLeaf){.block=child};
            adj_unpack(q,ds->meta.flags,ds->meta.marker,&l->high);
            if(l->high.td!=s->td || (s->n && !edge_before(&l[-1].high,&l->high)))
                GUARD_ERROR("unordered span bounds");
            s->n++;
        }
    }
    pfree(data);
}

/* Deletions can remove complete leaves. Queue the unused tail without
 * claiming another page. */
static void
span_drop(Pool *ds,BlockNumber block)
{
    Oid types[]={INT8OID,INT8OID};
    Datum vals[]={Int64GetDatum(ds->meta.generation),Int64GetDatum(block)};
    if(SPI_execute_with_args("INSERT INTO pgadj.retired_leaf(generation,block) VALUES($1,$2)",
                            2,types,vals,NULL,false,0)!=SPI_OK_INSERT)
        GUARD_ERROR("cannot retire merged leaf");
}

static unsigned
span_range(Span *s,unsigned start,unsigned end,Adj *changes,unsigned edits,
           int mode,int64 *arcs,char *keys)
{
    Pool *ds=s->pool;
    unsigned w=s->w,td=s->td,n=0,i=0,j=0,k=0,cap,pages,key,stride;
    bool prop=covered(&ds->meta,td),packed=prop;
    Adj *src=palloc_array(Adj,(Size)(end-start)*SHORT_CAP),*out;
    char *data=palloc(BODY);
    for(unsigned l=start;l<end;l++){
        Buffer b=group_page(ds,s->leaf[l].block,s->vid,td);
        Page p=BufferGetPage(b);
        GraphHeader *h=header(p);
        unsigned count=h->count;
        const char *values;
        if(h->kind!=DLEAF_PAGE || count>SHORT_CAP) GUARD_ERROR("invalid span leaf");
        values=prop?PAYLOAD(p)+count*(IS_SHORT(h)?8:w):NULL;
        if(IS_SHORT(h)) short_group(PAYLOAD(p),h->marker,td,count,values,src+n);
        else adj_unpack_group(PAYLOAD(p),h->flags,h->marker,td,count,values,src+n);
        UnlockReleaseBuffer(b);
        n+=count;
        if(adj_cmp(src+n-1,&s->leaf[l].high)) GUARD_ERROR("wrong upper key in span");
    }
    *arcs+=n;
    out=palloc_array(Adj,n+edits);
    while(i<n || j<edits){
        if(j==edits || (i<n && edge_before(src+i,changes+j))) out[k++]=src[i++];
        else if(i==n || edge_before(changes+j,src+i)){
            if(mode!=1) GUARD_ERROR("missing batched edge");
            out[k++]=changes[j++];
        }else{
            if(mode==1) GUARD_ERROR("duplicate batched edge");
            if(mode==2) out[k++]=changes[j];
            j++;i++;
        }
    }
    for(i=0;packed && i<k;i++) packed=short_key_ok(out+i);
    key=packed?8:w;
    stride=key+(prop?8:0);
    cap=BODY/stride;
    pages=(k+cap-1)/cap;
    for(i=0,j=0;i<pages;i++){
        unsigned count=part(k,pages,i);
        BlockNumber child;
        for(unsigned f=0;f<count;f++){
            Adj *a=out+j++;
            if(packed) short_pack(data+key*f,a);
            else adj_pack(data+key*f,&ds->meta,a);
            if(prop) memcpy(data+count*key+8*f,&a->prop,8);
        }
        if(start+i<end)
            child=replace_leaf(ds,s->leaf[start+i].block,s->vid,td,count,0,packed?SHORT_LEAF:0,data,count*stride);
        else
            child=emit(ds,DLEAF_PAGE,s->vid,td,count,packed?SHORT_LEAF:0,0,data,count*stride);
        upper(ds,child,s->vid,td,0,keys+i*(w+8));
    }
    for(i=start+pages;i<end;i++) span_drop(ds,s->leaf[i].block);
    pfree(src);pfree(out);pfree(data);
    return pages;
}

static bool
span_edit(Pool *ds,uint64 vid,Route *route,DenseGroup *groups,unsigned ng,
          DenseGroup *g,Adj *change,unsigned edits,int mode,int64 *arcs)
{
    Span s={.pool=ds,.vid=vid,.td=g->td,.w=layouts[ds->meta.flags].edge_width,.cap=64,.bcap=8};
    unsigned j=0,used=0,slot=s.w+8,level=0;
    char *keys;
    s.leaf=palloc_array(SpanLeaf,s.cap);
    s.branch=palloc_array(BlockNumber,s.bcap);
    span_collect(&s,g->root,0);
    if(!s.n || s.leaf[s.n-1].block!=g->last) GUARD_ERROR("invalid span end");
    /* Short covered keys can grow into full-width keys. Bound by the
     * ordinary page capacity, plus one rounding slot per old leaf. */
    keys=palloc(mul_size((Size)4*s.n+edits,slot));
    for(unsigned i=0;i<s.n;i++){
        unsigned lo=j;
        while(j<edits && (i+1==s.n || !edge_before(&s.leaf[i].high,change+j))) j++;
        s.leaf[i].end=j;
        if(lo!=j){
            s.leaf[i].dirty=true;
            if(mode==3){
                if(i) s.leaf[i-1].dirty=true;
                if(i+1<s.n) s.leaf[i+1].dirty=true;
            }
        }
    }
    for(unsigned i=0;i<s.n;){
        SpanLeaf *l=s.leaf+i;
        char *q=keys+used*slot;
        CHECK_FOR_INTERRUPTS();
        if(!l->dirty){
            adj_pack(q,&ds->meta,&l->high);
            s32(q+s.w,l->block);
            s32(q+s.w+4,0);
            used++;i++;
        }else{
            unsigned start=i,from=i?s.leaf[i-1].end:0;
            while(i<s.n && s.leaf[i].dirty) i++;
            used+=span_range(&s,start,i,change+from,s.leaf[i-1].end-from,mode,arcs,q);
        }
    }
    if(!used) GUARD_ERROR("empty span");
    g->last=g32(keys+(used-1)*slot+s.w);
    g->first=used==1?g->last:0;
    while(used>1){
        unsigned parents=1+(used-1)/BRANCH_CAP(ds->meta.flags);
        level++;
        for(unsigned i=0,pos=0;i<parents;i++){
            unsigned count=part(used,parents,i);
            BlockNumber child=emit(ds,VERSION_BRANCH,vid,g->td,count,level,0,keys+pos*slot,count*slot);
            pos+=count;
            upper(ds,child,vid,g->td,level,keys+i*slot);
        }
        used=parents;
    }
    for(unsigned i=0;i<s.nb;i++) queue_aux(ds,DINTERNAL_PAGE,0,s.branch[i],0);
    g->root=g32(keys+s.w);
    if(mode==1) g->count+=edits;
    if(mode==3) g->count-=edits;
    if(!route) return true;
    if(dense_layout==2 && ng==1 && g->first==g->last)
        route->dense=(GraphRef){g->root,DIRECT_SLOT,g->td};
    else
        route->dense=directory_write(ds,vid,groups,ng);
    return true;
}

/* A full owner repack retains no children, including when the last
 * Dense group disappears. Visit separators, then retire leaves in sets.
 * A shared pair has two logical groups but exactly one physical page. */
#include "utils/array.h"
void
dense_unlink_tree(Pool *ds,uint64 vid,GraphRef ref)
{
    Stats stats={0};
    unsigned ng;
    DenseGroup *groups;
    if(ref.slot==DIRECT_SLOT){
        span_drop(ds,ref.block);
        return;
    }
    groups=directory_read(ds,vid,ref,0,&ng,&stats);
    for(unsigned i=0;i<ng;i++){
        DenseGroup *g=groups+i;
        Span s={.pool=ds,.vid=vid,.td=g->td,.w=layouts[ds->meta.flags].edge_width,.cap=64,.bcap=8};
        if(i && g->root==g[-1].root) continue;
        if(g->first==g->last){
            span_drop(ds,g->root);
            continue;
        }
        s.leaf=palloc_array(SpanLeaf,s.cap);
        s.branch=palloc_array(BlockNumber,s.bcap);
        span_collect(&s,g->root,0);
        for(unsigned j=0;j<s.nb;j++) queue_aux(ds,DINTERNAL_PAGE,0,s.branch[j],0);
        for(unsigned j=0;j<s.n;){
            unsigned n=Min(s.n-j,4096);
            Datum *arr=palloc_array(Datum,n);
            Oid types[]={INT8OID,INT8ARRAYOID};
            Datum vals[]={Int64GetDatum(ds->meta.generation),0};
            for(unsigned k=0;k<n;k++) arr[k]=Int64GetDatum(s.leaf[j+k].block);
            vals[1]=PointerGetDatum(construct_array(arr,n,INT8OID,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE));
            if(SPI_execute_with_args("INSERT INTO pgadj.retired_leaf(generation,block) "
                                     "SELECT $1, pg_catalog.unnest($2)",2,types,vals,NULL,false,0)!=SPI_OK_INSERT ||
               SPI_processed!=n) GUARD_ERROR("bad retired tree");
            j+=n;
        }
        pfree(s.leaf);
        pfree(s.branch);
    }
}
