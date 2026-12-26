/* Copy the search path, then let slot_history publish the new root. A
 * replacement never rewrites a sibling or assumes a TID is a logical ID.
 * A zero first block marks a branch-ordered tree (see copied_descend). */
#include "executor/spi.h"
#include "utils/snapmgr.h"
#include "utils/xid8.h"
#include "utils/lsyscache.h"
#include "catalog/namespace.h"
#include "access/table.h"

PG_FUNCTION_INFO_V1(pgadj_past_horizon);
Datum
pgadj_past_horizon(PG_FUNCTION_ARGS)
{
    Relation rel=table_open(get_relname_relid("slot_history",get_namespace_oid("pgadj",false)),AccessShareLock);
    bool safe=GlobalVisTestIsRemovableFullXid(GlobalVisTestFor(rel),PG_GETARG_FULLTRANSACTIONID(0));
    table_close(rel,AccessShareLock);
    PG_RETURN_BOOL(safe);
}

/* At most one page per replacement. The OLD leaf cannot be reused by
 * this transaction. Aborting restores the queue entry, not a live page.
 * A cached plan keeps the queue operation bounded even for small edits. */
static BlockNumber
retire_leaf(Pool *ds,BlockNumber blk)
{
    static SPIPlanPtr plan;
    Oid types[]={INT8OID,INT8OID};
    Datum vals[]={Int64GetDatum(ds->meta.generation),Int64GetDatum(blk)};
    bool null;
    int64 page;
    if(!plan){
        SPIPlanPtr tmp=SPI_prepare(
            "WITH candidate AS MATERIALIZED (SELECT block,retired FROM pgadj.retired_leaf "
            "WHERE generation=$1 ORDER BY retired,block LIMIT 1 FOR UPDATE SKIP LOCKED), "
            "queued AS (INSERT INTO pgadj.retired_leaf(generation,block) VALUES($1,$2)) "
            "DELETE FROM pgadj.retired_leaf d USING candidate c WHERE d.generation=$1 "
            "AND d.block=c.block AND pgadj._past_horizon(c.retired) RETURNING d.block",2,types);
        if(!tmp || SPI_keepplan(tmp)) GUARD_ERROR("retirement plan");
        plan=tmp;
    }
    if(SPI_execute_plan(plan,vals,NULL,false,0)!=SPI_OK_DELETE_RETURNING || SPI_processed>1)
        GUARD_ERROR("retirement queue");
    if(!SPI_processed) return 0;
    page=DatumGetInt64(SPI_getbinval(SPI_tuptable->vals[0],SPI_tuptable->tupdesc,1,&null));
    /* The queue can contain a page appended after our pool was opened. */
    if(!null && page>ds->meta.count) ds->meta.count=pgadj_pool_size(ds->r,&ds->meta);
    if(null || page<=0 || page==blk || page>ds->meta.count) GUARD_ERROR("bad recycled leaf");
    return page;
}

static BlockNumber
replace_leaf(Pool *ds,BlockNumber old,uint64 vid,unsigned td,unsigned n,unsigned cut,
             unsigned level,const char *payload,unsigned len)
{
    BlockNumber freeblk=retire_leaf(ds,old);
    Buffer b;
    GenericXLogState *wal;
    Page p;
    GraphHeader *h;
    int kind=cut?DPAIR_PAGE:DLEAF_PAGE;
    if(!freeblk) return emit(ds,kind,vid,td,n,level,cut,payload,len);
    if(!len || len>BODY) GUARD_ERROR("invalid leaf replacement");
    b=pool_get(ds,freeblk,BUFFER_LOCK_EXCLUSIVE);
    if(header(BufferGetPage(b))->kind!=DLEAF_PAGE && header(BufferGetPage(b))->kind!=DPAIR_PAGE)
        GUARD_ERROR("unexpected recycled kind");
    wal=GenericXLogStart(ds->r);
    p=GenericXLogRegisterBuffer(wal,b,GENERIC_XLOG_FULL_IMAGE);
    h=header(p);
    h->kind=kind;h->owner=td;h->nentries=vid;h->count=n;
    s32((char *)h->reserved,cut);
    s32((char *)h->reserved+4,level);
    memcpy(PAYLOAD(p),payload,len);
    memset(PAYLOAD(p)+len,0,BODY-len);
    GenericXLogFinish(wal);
    UnlockReleaseBuffer(b);
    return freeblk;
}

typedef struct EditPath {
    char *data;
    unsigned index,count;
    BlockNumber origin;
} EditPath;

static bool
edge_before(const Adj *a,const Adj *b)
{
    if(a->td!=b->td) return a->td<b->td;
    return a->neighbor<b->neighbor ||
           (a->neighbor==b->neighbor && a->eid<b->eid);
}

/* A shared OUT/IN page owns two independent key and value arrays. Merge
 * both directions as one sorted stream, including both sides of loops.
 * Never publish just one half, even when only one direction changed. */
static bool
edit_pair(Pool *ds,uint64 vid,Route *r,DenseGroup *groups,Adj *change,
          unsigned edits,int mode,int64 *arcs)
{
    BlockNumber blk=groups?groups[0].root:r->dense.block;
    unsigned td=groups?groups[0].td:r->dense.gen;
    Buffer b;
    Page p;
    GraphHeader *h;
    unsigned split,n,w=layouts[ds->meta.flags].edge_width,key,stride;
    unsigned a=0,j=0,k=0,cut=0;
    bool packed,prop=covered(&ds->meta,td);
    Adj *src,*out;
    char *payload;
    if((change->td&~1U)!=td) return false;
    b=pool_get(ds,blk,BUFFER_LOCK_SHARE);
    p=BufferGetPage(b);h=header(p);
    n=h->count;split=NEXT(h);packed=IS_SHORT(h);
    if(h->kind!=DPAIR_PAGE || h->owner!=td || h->nentries!=vid ||
       (groups && (groups[0].count!=split || groups[1].count!=n-split || groups[1].td!=td+1)))
        GUARD_ERROR("invalid paired leaf");
    key=packed?8:w;stride=key+(prop?8:0);
    if(n>BODY/stride || !split || split>=n) GUARD_ERROR("invalid paired bounds");
    src=palloc_array(Adj,n);
    for(unsigned d=0;d<2;d++){
        unsigned off=d?split:0,m=d?n-split:split;
        const char *q=PAYLOAD(p)+off*stride,*values=prop?q+m*key:NULL;
        if(packed) short_group(q,h->marker,td+d,m,values,src+off);
        else adj_unpack_group(q,h->flags,h->marker,td+d,m,values,src+off);
    }
    UnlockReleaseBuffer(b);
    *arcs+=n;
    out=palloc_array(Adj,n+edits);
    while(a<n || j<edits){
        if(j==edits || (a<n && edge_before(src+a,change+j))) out[k++]=src[a++];
        else if(a==n || edge_before(change+j,src+a)){
            if(mode!=1) GUARD_ERROR("missing paired key");
            out[k++]=change[j++];
        }else{
            if(mode==1) GUARD_ERROR("duplicate paired key");
            if(mode==2) out[k++]=change[j];
            a++;j++;
        }
    }
    for(unsigned i=0;i<k;i++){
        if(out[i].td==td) cut++;
        if(packed && !short_key_ok(out+i)) packed=false;
    }
    key=packed?8:w;stride=key+(prop?8:0);
    if(!cut || cut==k || k>BODY/stride || (mode==3 && k<127)) return false;
    payload=palloc(BODY);
    for(unsigned i=0;i<k;i++){
        unsigned off=i<cut?0:cut,m=i<cut?cut:k-cut;
        char *q=payload+off*stride;
        if(packed) short_pack(q+key*(i-off),out+i);
        else adj_pack(q+key*(i-off),&ds->meta,out+i);
        if(prop) memcpy(q+key*m+8*(i-off),&out[i].prop,8);
    }
    blk=replace_leaf(ds,blk,vid,td,k,cut,packed?SHORT_LEAF:0,payload,stride*k);
    if(groups){
        groups[0]=(DenseGroup){td,blk,blk,blk,cut};
        groups[1]=(DenseGroup){td+1,blk,blk,blk,k-cut};
        r->dense=directory_write(ds,vid,groups,2);
    }else r->dense.block=blk;
    return true;
}

#include "dense_span.inc"

static bool
edit_group(Pool *ds,uint64 vid,Route *r,Adj *change,unsigned edits,int mode,int64 *arcs,
           DenseGroup *groups,unsigned ng)
{
    unsigned td=change->td,w=layouts[ds->meta.flags].edge_width,slot=w+8;
    unsigned height=0,depth=0,n=0,key,cap,pages,pos=0;
    bool packed=false,prop=covered(&ds->meta,td);
    DenseGroup *g=NULL;
    DenseGroup local;
    bool direct=r && r->dense.slot==DIRECT_SLOT;
    EditPath path[8];
    BlockNumber blk,children[3]={0};
    Adj *items;
    char *payload;
    if(direct){
        Buffer b;
        GraphHeader *h;
        if((r->dense.gen>>1)!=(td>>1)) return false;
        b=pool_get(ds,r->dense.block,BUFFER_LOCK_SHARE);
        h=header(BufferGetPage(b));
        if(h->kind==DPAIR_PAGE){
            UnlockReleaseBuffer(b);
            return edit_pair(ds,vid,r,NULL,change,edits,mode,arcs);
        }
        if(h->owner!=r->dense.gen) GUARD_ERROR("bad direct leaf type");
        local=(DenseGroup){td,h->block,h->block,h->block,h->count};
        UnlockReleaseBuffer(b);
        if(r->dense.gen!=td) return false;
        groups=&local;ng=1;
    }
    if(ng==2 && groups[0].root==groups[1].root)
        return edit_pair(ds,vid,r,groups,change,edits,mode,arcs);
    if(change[edits-1].td!=td) return false;
    for(unsigned j=0;j<ng;j++)
        if(groups[j].td==td){g=groups+j;break;}
    if(!g || (mode==3 && g->count<127+edits)) return false;
    /* A one-leaf group can coexist with large unrelated trees. The
     * two halves of a paired page must still be repacked together. */
    if(g->first==g->last){
        for(unsigned j=0;j<ng;j++)
            if(groups+j!=g && groups[j].root==g->root) return false;
    }
    items=NULL;
    payload=palloc(BODY);
    blk=g->root;
    for(;;){
        Buffer b=group_page(ds,blk,vid,td);
        Page p=BufferGetPage(b);
        GraphHeader *h=header(p);
        unsigned lo=0,hi=h->count;
        EditPath *step;
        BlockNumber child;
        if(!depth) height=LEVEL(h);
        if(LEVEL(h)+depth!=height) GUARD_ERROR("invalid Dense path height");
        if(h->kind==DLEAF_PAGE){
            const char *values;
            if((!depth && g->first!=g->last) || LEVEL(h)) GUARD_ERROR("invalid Dense edit leaf");
            packed=IS_SHORT(h);
            n=h->count;
            key=packed?8:w;
            if(!n || n>BODY/(key+(prop?8:0))) GUARD_ERROR("invalid Dense capacity");
            if(mode==2 && packed)
                for(unsigned i=0;i<edits;i++) if(!short_key_ok(change+i)){key=w;break;}
            if(mode==2 && (!packed || key==8)){
                /* Copy encoded columns once. Search on the logical key, not
                 * the old heap pointer. The payload is separate from keys. */
                memcpy(payload,PAYLOAD(p),n*(key+(prop?8:0)));
                UnlockReleaseBuffer(b);
                for(unsigned i=0;i<edits;i++){
                    Adj *v=change+i;
                    bool found=false;
                    lo=pos;hi=n;
                    while(lo<hi){
                        /* Nearby ordered edits share a monotonically
                         * advancing cursor. Sparse edits use binary seek. */
                        unsigned mid=edits*8>=n?lo:lo+(hi-lo)/2;
                        Adj cur;
                        if(packed) short_unpack(payload+mid*key,td,ds->meta.marker,&cur);
                        else adj_unpack(payload+mid*key,ds->meta.flags,ds->meta.marker,&cur);
                        (*arcs)++;
                        if(cur.td!=td) GUARD_ERROR("wrong leaf tag");
                        if(edge_before(&cur,v)) lo=mid+1;
                        else if(edge_before(v,&cur)) hi=mid;
                        else {found=true;pos=mid;break;}
                    }
                    if(!found) GUARD_ERROR("missing Dense key");
                    if(packed) short_pack(payload+pos*key,v);
                    else adj_pack(payload+pos*key,&ds->meta,v);
                    if(prop) memcpy(payload+n*key+pos*8,&v->prop,8);
                    pos++;
                }
                pages=1;
                children[0]=replace_leaf(ds,blk,vid,td,n,0,packed?SHORT_LEAF:0,payload,n*(key+(prop?8:0)));
                goto publish;
            }
            items=palloc_array(Adj,n+edits);
            values=prop?PAYLOAD(p)+n*(packed?8:w):NULL;
            if(packed) short_group(PAYLOAD(p),h->marker,td,n,values,items);
            else adj_unpack_group(PAYLOAD(p),h->flags,h->marker,td,n,values,items);
            UnlockReleaseBuffer(b);
            break;
        }
        if(depth==lengthof(path)) GUARD_ERROR("Dense edit path too deep");
        step=&path[depth++];
        step->origin=blk;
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
        if(edits>1 && step->index+1<step->count){
            Adj high;
            adj_unpack(step->data+step->index*slot,ds->meta.flags,ds->meta.marker,&high);
            if(edge_before(&high,change+edits-1))
                return span_edit(ds,vid,r,groups,ng,g,change,edits,mode,arcs);
        }
        child=g32(step->data+slot*step->index+w);
        if(!child || child>ds->meta.count || child==blk) GUARD_ERROR("invalid Dense edit path");
        blk=child;
    }
    *arcs+=n;
    for(unsigned i=0;i<edits;i++){
        Adj *v=change+i;
        while(pos<n && edge_before(items+pos,v)) pos++;
        if(mode==1){
            if(pos<n && !edge_before(v,items+pos)) GUARD_ERROR("duplicate Dense edge");
            memmove(items+pos+1,items+pos,(n-pos)*sizeof(Adj));
            n++;
        }else if(pos==n || edge_before(v,items+pos))
            GUARD_ERROR("missing Dense incidence");
        if(mode==3){
            n--;
            memmove(items+pos,items+pos+1,(n-pos)*sizeof(Adj));
        }else{
            items[pos++]=*v;
            if(packed && !short_key_ok(v)) packed=false;
        }
    }
    key=packed?8:w;
    cap=BODY/(key+(prop?8:0));
    pages=(n+cap-1)/cap;
    /* Decide on a fallback before allocating any durable pages. */
    if(depth && (!n || (mode==3 && n<cap/2) || pages>lengthof(children) ||
       path[depth-1].count+pages-1>BRANCH_CAP(ds->meta.flags)))
        return span_edit(ds,vid,r,groups,ng,g,change,edits,mode,arcs);
    if(!n || pages>lengthof(children)) return false;
    for(unsigned j=0,off=0;j<pages;j++){
        unsigned size=part(n,pages,j);
        for(unsigned i=0;i<size;i++){
            Adj *a=items+off++;
            if(packed) short_pack(payload+key*i,a);
            else adj_pack(payload+key*i,&ds->meta,a);
            if(prop) memcpy(payload+size*key+8*i,&a->prop,8);
        }
        children[j]=j?emit(ds,DLEAF_PAGE,vid,td,size,packed?SHORT_LEAF:0,0,
                         payload,size*(key+(prop?8:0))):
                    replace_leaf(ds,blk,vid,td,size,0,packed?SHORT_LEAF:0,
                         payload,size*(key+(prop?8:0)));
    }
publish:
    if(blk==g->last) g->last=children[pages-1];
    if(!depth && pages>1){
        for(unsigned j=0;j<pages;j++)
            upper(ds,children[j],vid,td,0,payload+j*slot);
        children[0]=emit(ds,VERSION_BRANCH,vid,td,pages,1,0,payload,pages*slot);
    }
    for(unsigned h=1;h<=depth;h++){
        EditPath *step=&path[depth-h];
        char *at=step->data+step->index*slot;
        unsigned count=step->count+pages-1;
        if(pages>1)
            memmove(at+slot*pages,at+slot,(step->count-step->index-1)*slot);
        for(unsigned j=0;j<pages;j++)
            upper(ds,children[j],vid,td,h-1,at+j*slot);
        children[0]=emit(ds,VERSION_BRANCH,vid,td,count,h,0,step->data,count*slot);
        queue_aux(ds,DINTERNAL_PAGE,0,step->origin,0);
        pages=1;
    }
    g->root=children[0];
    g->first=(!depth && pages==1)?g->root:0;
    if(mode==1) g->count+=edits;
    if(mode==3) g->count-=edits;
    if(!r) return true; /* caller publishes all groups atomically */
    if(direct && g->first) r->dense.block=g->root;
    else r->dense=directory_write(ds,vid,groups,ng);
    return true;
}

/* Changes are sorted by (type, direction, neighbor, EID). Preflight the
 * whole set before retiring a leaf. A mixed XD/Dense batch or a demotion
 * must fall back before any durable changes have been made. */
bool
dense_edit(Pool *ds,uint64 vid,Route *r,Adj *change,unsigned edits,int mode,int64 *arcs)
{
    Stats stats={0};
    unsigned ng=0,first=change[0].td,last=change[edits-1].td;
    DenseGroup *groups;
    if(r->dense.slot==DIRECT_SLOT){
        if((first>>1)!=(last>>1)) return false;
        return edit_group(ds,vid,r,change,edits,mode,arcs,NULL,0);
    }
    groups=directory_read(ds,vid,r->dense,0,&ng,&stats);
    if(ng==2 && groups[0].root==groups[1].root &&
       ((first>>1)!=(groups[0].td>>1) || (last>>1)!=(first>>1))) return false;
    if(first==last || (ng==2 && groups[0].root==groups[1].root))
        return edit_group(ds,vid,r,change,edits,mode,arcs,groups,ng);
    if(mode==1) return false;
    for(unsigned i=0,j=0,end;i<edits;i=end){
        unsigned td=change[i].td;
        for(end=i+1;end<edits && change[end].td==td;end++);
        while(j<ng && groups[j].td<td) j++;
        if(j==ng || groups[j].td!=td || (mode==3 && groups[j].count<127+end-i))
            return false;
        /* A larger encoded TID may split an already full short leaf. */
        if(mode==2) for(unsigned k=i;k<end;k++)
            if(covered(&ds->meta,td) && !short_key_ok(change+k)) return false;
    }
    for(unsigned i=0,end;i<edits;i=end){
        for(end=i+1;end<edits && change[end].td==change[i].td;end++);
        if(!edit_group(ds,vid,NULL,change+i,end-i,mode,arcs,groups,ng))
            GUARD_ERROR("invalid preflight for Dense groups");
    }
    r->dense=directory_write(ds,vid,groups,ng);
    return true;
}
