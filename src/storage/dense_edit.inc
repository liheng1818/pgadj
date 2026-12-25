/* Copy the search path, then let slot_history publish the new root. A
 * replacement never rewrites a sibling or assumes a TID is a logical ID.
 * A zero first block marks a branch-ordered tree (see copied_descend). */
typedef struct EditPath {
    char *data;
    unsigned index,count;
} EditPath;

static bool
edge_before(const Adj *a,const Adj *b)
{
    return a->neighbor<b->neighbor ||
           (a->neighbor==b->neighbor && a->eid<b->eid);
}

bool
dense_edit(Pool *ds,uint64 vid,Route *r,Adj *change,int mode,int64 *arcs)
{
    Stats stats={0};
    unsigned ng,td=change->td,w=layouts[ds->meta.flags].edge_width,slot=w+8;
    unsigned depth=0,n=0,key,cap,pages,pos=0;
    bool packed=false,prop=covered(&ds->meta,td);
    DenseGroup *groups,*g=NULL;
    EditPath path[8];
    BlockNumber blk,children[3];
    Adj *items;
    char *payload;
    if(r->dense.slot==DIRECT_SLOT) return false;
    groups=directory_read(ds,vid,r->dense,0,&ng,&stats);
    for(unsigned j=0;j<ng;j++)
        if(groups[j].td==td){g=groups+j;break;}
    if(!g || (mode==3 && g->count<=127)) return false;
    /* A one-leaf group can coexist with large unrelated trees. The
     * two halves of a paired page must still be repacked together. */
    if(g->first==g->last){
        if(mode!=2) return false;
        for(unsigned j=0;j<ng;j++)
            if(groups+j!=g && groups[j].root==g->root) return false;
    }
    items=palloc_array(Adj,SHORT_CAP+1);
    blk=g->root;
    for(;;){
        Buffer b=group_page(ds,blk,vid,td);
        Page p=BufferGetPage(b);
        GraphHeader *h=header(p);
        unsigned lo=0,hi=h->count;
        EditPath *step;
        BlockNumber child;
        if(h->kind==DLEAF_PAGE){
            const char *values;
            if((!depth && g->first!=g->last) || LEVEL(h)) GUARD_ERROR("invalid Dense edit leaf");
            packed=IS_SHORT(h);
            n=h->count;
            values=prop?PAYLOAD(p)+n*(packed?8:w):NULL;
            if(packed) short_group(PAYLOAD(p),h->marker,td,n,values,items);
            else adj_unpack_group(PAYLOAD(p),h->flags,h->marker,td,n,values,items);
            UnlockReleaseBuffer(b);
            break;
        }
        if(depth==lengthof(path)) GUARD_ERROR("Dense edit path too deep");
        step=&path[depth++];
        step->count=h->count;
        step->data=palloc(BODY);
        memcpy(step->data,PAYLOAD(p),h->count*slot);
        UnlockReleaseBuffer(b);
        while(lo<hi){
            Adj a;
            unsigned mid=lo+(hi-lo)/2;
            adj_unpack(step->data+mid*slot,ds->meta.flags,ds->meta.marker,&a);
            if(a.td!=td) GUARD_ERROR("bad Dense separator");
            if(edge_before(&a,change)) lo=mid+1;else hi=mid;
        }
        step->index=Min(lo,step->count-1);
        child=g32(step->data+slot*step->index+w);
        if(!child || child>=blk) GUARD_ERROR("invalid Dense edit path");
        blk=child;
    }
    *arcs+=n;
    while(pos<n && edge_before(items+pos,change)) pos++;
    if(mode==1){
        if(pos<n && !edge_before(change,items+pos)) GUARD_ERROR("duplicate Dense edge");
        memmove(items+pos+1,items+pos,(n-pos)*sizeof(Adj));
        n++;
    }else if(pos==n || edge_before(change,items+pos))
        GUARD_ERROR("missing Dense incidence");
    if(mode==3){
        n--;
        memmove(items+pos,items+pos+1,(n-pos)*sizeof(Adj));
    }else{
        items[pos]=*change;
        if(packed && !short_key_ok(change)) packed=false;
    }
    key=packed?8:w;
    cap=BODY/(key+(prop?8:0));
    pages=(n+cap-1)/cap;
    /* Decide on a fallback before allocating any durable pages. */
    if(!n || (mode==3 && n<cap/2) || pages>lengthof(children) ||
       (depth && path[depth-1].count+pages-1>BRANCH_CAP(ds->meta.flags))) return false;
    payload=palloc(BODY);
    for(unsigned j=0,off=0;j<pages;j++){
        unsigned size=part(n,pages,j);
        for(unsigned i=0;i<size;i++){
            Adj *a=items+off++;
            if(packed) short_pack(payload+key*i,a);
            else adj_pack(payload+key*i,&ds->meta,a);
            if(prop) memcpy(payload+size*key+8*i,&a->prop,8);
        }
        children[j]=emit(ds,DLEAF_PAGE,vid,td,size,packed?SHORT_LEAF:0,0,
                         payload,size*(key+(prop?8:0)));
    }
    if(blk==g->last) g->last=children[pages-1];
    if(!depth && pages>1){
        for(unsigned j=0;j<pages;j++)
            upper(ds,children[j],vid,td,0,payload+j*slot);
        children[0]=emit(ds,DINTERNAL_PAGE,vid,td,pages,1,0,payload,pages*slot);
    }
    for(unsigned h=1;h<=depth;h++){
        EditPath *step=&path[depth-h];
        char *at=step->data+step->index*slot;
        unsigned count=step->count+pages-1;
        if(pages>1)
            memmove(at+slot*pages,at+slot,(step->count-step->index-1)*slot);
        for(unsigned j=0;j<pages;j++)
            upper(ds,children[j],vid,td,h-1,at+j*slot);
        children[0]=emit(ds,DINTERNAL_PAGE,vid,td,count,h,0,step->data,count*slot);
        pages=1;
    }
    g->root=children[0];
    g->first=(!depth && pages==1)?g->root:0;
    if(mode==1) g->count++;
    if(mode==3) g->count--;
    r->dense=directory_write(ds,vid,groups,ng);
    return true;
}
