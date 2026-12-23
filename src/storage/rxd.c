/* Static relationship routing. Temporary sort keys use network order so
 * PostgreSQL bytea ordering agrees with unsigned lexicographic key order. */
#include "rxd.h"
#include "port/pg_bswap.h"
#include "utils/builtins.h"

typedef struct Group {
    unsigned td,first,n;
    bool dense;
} Group;

void
edge_sort_put(Tuplesortstate *sort,uint64 vid,Adj *e)
{
    union { uint64 align; char data[VARHDRSZ+32]; } key;
    char *q=key.data+VARHDRSZ;
    SET_VARSIZE(key.data,sizeof(key.data));
    s64(q,pg_hton64(vid));
    s16(q+8,pg_hton16(e->td));
    s64(q+10,pg_hton64(e->neighbor));
    s64(q+18,pg_hton64(e->eid));
    s32(q+26,pg_hton32(ItemPointerGetBlockNumber(&e->root)));
    s16(q+30,pg_hton16(ItemPointerGetOffsetNumber(&e->root)));
    tuplesort_putdatum(sort,PointerGetDatum(key.data),false);
}

static void
flush_owner(Pool *xd,Pool *ds,PublishRoute publish,void *ctx,uint64 vid,Adj *items,unsigned n)
{
    Route route={0};
    route_write(xd,ds,vid,items,n,&route);
    /* Verify children before making their references reachable. Only a
     * single bounded owner is resident alongside the sort. */
    if(route.xd.block || route.dense.block){
        unsigned i,got;
        Adj *check=route_read(xd,ds,vid,&route,0,2,&got);
        if(got!=n) GUARD_ERROR("relationship count changed before publication");
        for(i=0;i<n;i++)
            if(adj_cmp(&check[i],&items[i])) GUARD_ERROR("relationship key changed before publication");
        pfree(check);
    }
    publish(ctx,vid,&route);
}

void
edge_sort_finish(Tuplesortstate *sort,Pool *xd,Pool *ds,PublishRoute publish,void *ctx,uint64 roots)
{
    uint64 vid=0,seen=0;
    unsigned cap=32,n=0;
    unsigned limit=XD_DIR_MAX*LEAF_CAP(xd->meta.flags)+XD_BUDGET/16;
    Adj *items=palloc(cap*sizeof(Adj));
    Datum d;
    bool null;
    TuplesortInstrumentation stats;
    tuplesort_performsort(sort);
    while(tuplesort_getdatum(sort,true,false,&d,&null,NULL)){
        const char *q;
        uint64 owner;
        Adj *a;
        CHECK_FOR_INTERRUPTS();
        if(null || VARSIZE_ANY_EXHDR(DatumGetPointer(d))!=32) GUARD_ERROR("invalid sorted key");
        q=VARDATA_ANY(DatumGetPointer(d));
        owner=pg_ntoh64(g64(q));
        if(n && owner!=vid){
            flush_owner(xd,ds,publish,ctx,vid,items,n);
            n=0;
        }
        vid=owner;
        if(n>=limit) GUARD_ERROR("vertex exceeds C-stage Dense capacity");
        if(n==cap){
            cap=Min(cap*2,limit);
            items=repalloc(items,cap*sizeof(Adj));
        }
        a=&items[n++];
        a->td=pg_ntoh16(g16(q+8));
        a->neighbor=pg_ntoh64(g64(q+10));
        a->eid=pg_ntoh64(g64(q+18));
        ItemPointerSet(&a->root,pg_ntoh32(g32(q+26)),pg_ntoh16(g16(q+30)));
        if(n>1 && adj_cmp(a-1,a)>=0) GUARD_ERROR("duplicate or unsorted index root");
        seen++;
    }
    if(n) flush_owner(xd,ds,publish,ctx,vid,items,n);
    if(seen!=roots*2) GUARD_ERROR("incomplete bidirectional build");
    tuplesort_get_stats(sort,&stats);
    elog(LOG,"pgadj sorted incidences=" UINT64_FORMAT " space=%s kb=" INT64_FORMAT,
         seen,tuplesort_space_type_name(stats.spaceType),(int64)stats.spaceUsed);
    tuplesort_end(sort);
    pfree(items);
}

/* Count the two directions of a type together. Re-evaluate encoded size
 * after each move. Ascending type order makes the first maximum win ties. */
void
route_write(Pool *xd,Pool *ds,uint64 vid,Adj *items,unsigned n,Route *r)
{
    unsigned l=xd->meta.flags,stride=layouts[l].edge_width;
    unsigned ng=0,i,j,k,used,rem=n,groups,dirs=0,pos,si=0,di=0;
    char slot[XD_BUDGET]={0},directory[XD_BUDGET]={0};
    Group *g;
    if(n<=3){
        r->n=n;
        memcpy(r->in,items,n*sizeof(Adj));
        return;
    }
    g=palloc0(sizeof(Group)*Min(n,XD_DIR_MAX+XD_BUDGET/16));
    for(i=0;i<n;i++){
        if(!i || items[i].td!=items[i-1].td){
            if(ng>=XD_DIR_MAX+XD_BUDGET/16) GUARD_ERROR("large Dense directory requires stage D");
            g[ng].td=items[i].td;
            g[ng++].first=i;
        }
        g[ng-1].n++;
    }
    groups=ng;
    used=16+8*ng+n*stride;
    while(used>layouts[l].sparse_budget){
        unsigned best=0,beg=0,end=0;
        for(i=0;i<ng;i=j){
            unsigned bytes=0;
            for(j=i;j<ng && (g[j].td>>1)==(g[i].td>>1);j++)
                if(!g[j].dense) bytes+=8+stride*g[j].n;
            if(bytes>best){best=bytes;beg=i;end=j;}
        }
        if(!best || dirs+end-beg>XD_DIR_MAX) GUARD_ERROR("large Dense directory requires stage D");
        for(i=beg;i<end;i++){
            g[i].dense=true;
            rem-=g[i].n;
            dirs++;
            groups--;
        }
        used-=best;
    }
    pos=16+groups*8;
    for(i=0;i<ng;i++){
        Group *a=&g[i];
        Adj *start=items+a->first;
        if(a->dense){
            BlockNumber leaf=pool_leaf(ds,vid,a->td,start,a->n);
            char *entry=directory+16+24*di++;
            s32(entry,a->td);
            s32(entry+4,leaf);
            s32(entry+8,leaf);
            s32(entry+12,leaf);
            s64(entry+16,a->n);
        }else if(rem<=3){
            for(k=0;k<a->n;k++) r->in[r->n++]=start[k];
        }else{
            char *entry=slot+16+8*si++;
            s16(entry,a->td);
            s16(entry+2,pos);
            s16(entry+4,a->n);
            s16(entry+6,stride);
            for(k=0;k<a->n;k++){
                adj_pack(slot+pos,l,&start[k]);
                pos+=stride;
            }
        }
    }
    if(rem>3){
        if(pos!=used || si!=groups) GUARD_ERROR("sparse length mismatch");
        s64(slot,vid);
        s16(slot+10,groups);
        s16(slot+12,rem);
        s16(slot+14,used);
        r->xd=pool_write(xd,slot,used);
    }
    if(dirs){
        s64(directory,vid);
        s16(directory+10,dirs);
        s16(directory+12,dirs);
        s16(directory+14,16+24*dirs);
        r->dense=pool_write(ds,directory,16+24*dirs);
    }
    pfree(g);
}

static bool
match(unsigned td,int type,int dir)
{
    return (!type || (td>>1)==type) && (dir==2 || dir==(td&1));
}

/* Validate all directory entries before calculating any payload address.
 * Lookup can then skip unrelated payloads and Dense leaf pages. */
static unsigned
start_group(const char *p,unsigned count,unsigned step,unsigned type)
{
    unsigned lo=0,hi=count;
    if(!type || count<=6) return 0;
    while(lo<hi){
        unsigned mid=(lo+hi)/2;
        const char *e=p+16+step*mid;
        unsigned td=step==8 ? g16(e) : g32(e);
        if(td<type*2) lo=mid+1;
        else hi=mid;
    }
    return lo;
}
static int
compare_adj(const void *a,const void *b)
{
    return adj_cmp((Adj *)a,(Adj *)b);
}

Adj *
route_read(Pool *xd,Pool *ds,uint64 vid,Route *r,int type,int dir,unsigned *n)
{
    char slot[XD_BUDGET],directory[XD_BUDGET];
    unsigned l=xd->meta.flags,stride=layouts[l].edge_width;
    unsigned i,j,prev=0,total=r->n,capacity=total,si=0;
    Adj *result;
    *n=0;
    bool dense_hit=false;
    /* A type owns both directions. Consult the exact directory before
     * fetching a sparse slot, even when only one direction is requested. */
    if(r->dense.block){
        unsigned w=pool_copy(ds,r->dense,vid,directory);
        unsigned used=g16(directory+14);
        r->dirs=g16(directory+10);
        if(!r->dirs || r->dirs!=g16(directory+12) || used!=16+24*r->dirs ||
           used>w || pool_width(used)!=w) GUARD_ERROR("invalid Dense directory length");
        prev=0;
        for(i=0;i<r->dirs;i++){
            const char *d=directory+16+24*i;
            unsigned td=g32(d),blk=g32(d+4);
            uint64 count=g64(d+16);
            if(td<2 || td>65535 || td<=prev || !blk || blk>ds->meta.count ||
               g32(d+8)!=blk || g32(d+12)!=blk || !count || count>LEAF_CAP(l))
                GUARD_ERROR("invalid Dense group or leaf range");
            if(type && (td>>1)==type) dense_hit=true;
            for(j=0;j<r->n;j++) if((r->in[j].td>>1)==(td>>1))
                GUARD_ERROR("type shared between Inline and Dense");
            prev=td;
            if(match(td,type,dir)) capacity+=count;
        }
    }
    if(r->xd.block && !dense_hit){
        unsigned pos,used,ng;
        prev=0;
        r->width=pool_copy(xd,r->xd,vid,slot);
        used=r->used=g16(slot+14);
        ng=r->groups=g16(slot+10);
        pos=16+8*ng;
        total=g16(slot+12);
        if(r->n || total<=3 || !ng || pos>used || used>r->width ||
           pool_width(used)!=r->width || pos+stride*total!=used)
            GUARD_ERROR("invalid RXD length or group count");
        for(i=0;i<ng;i++){
            const char *h=slot+16+8*i;
            unsigned td=g16(h),count=g16(h+4);
            if(td<2 || td<=prev || g16(h+2)!=pos || !count || g16(h+6)!=stride ||
               count>(used-pos)/stride) GUARD_ERROR("invalid RXD group boundary or order");
            prev=td;
            pos+=stride*count;
        }
        if(pos!=used) GUARD_ERROR("RXD payload size mismatch");
        for(i=used;i<r->width;i++) if(slot[i]) GUARD_ERROR("nonzero RXD padding");
        capacity+=total;
        for(i=0;i<r->dirs;i++){
            unsigned td=g32(directory+16+24*i);
            while(si<r->groups && (g16(slot+16+8*si)>>1)<(td>>1)) si++;
            if(si<r->groups && (g16(slot+16+8*si)>>1)==(td>>1))
                GUARD_ERROR("type shared between RXD and Dense");
        }
    }
    result=palloc(sizeof(Adj)*Max(capacity,1));
    for(i=0;i<r->n;i++) if(match(r->in[i].td,type,dir)) result[(*n)++]=r->in[i];
    for(i=start_group(slot,r->groups,8,type);i<r->groups;i++){
        const char *h=slot+16+8*i;
        unsigned td=g16(h),pos=g16(h+2),count=g16(h+4);
        if(type && (td>>1)>type) break;
        if(!match(td,type,dir)) continue;
        for(j=0;j<count;j++){
            Adj *a=&result[(*n)++];
            adj_unpack(slot+pos+j*stride,l,xd->meta.marker,a);
            if(a->td!=td || (j && adj_cmp(a-1,a)>=0)) GUARD_ERROR("bad RXD edge or order");
        }
    }
    for(i=start_group(directory,r->dirs,24,type);i<r->dirs;i++){
        const char *d=directory+16+24*i;
        unsigned td=g32(d),count=g64(d+16);
        if(type && (td>>1)>type) break;
        if(!match(td,type,dir)) continue;
        read_leaf(ds,g32(d+4),vid,td,result+*n,count);
        *n+=count;
    }
    if(r->dirs && total && !type && *n>1) qsort(result,*n,sizeof(Adj),compare_adj);
    return result;
}
