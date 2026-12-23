/* Static relationship routing. Temporary sort keys use network order so
 * PostgreSQL bytea ordering agrees with unsigned lexicographic key order. */
#include "rxd.h"
#include "port/pg_bswap.h"
#include "utils/builtins.h"
#include "utils/guc.h"

typedef struct Group {
    unsigned td;
    uint64 n;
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

typedef struct Weight {
    unsigned start,end;
    uint64 bytes;
} Weight;

static int
compare_weight(const void *x,const void *y)
{
    const Weight *a=x,*b=y;
    if(a->bytes!=b->bytes) return a->bytes>b->bytes ? -1 : 1;
    return (a->start>b->start)-(a->start<b->start);
}

static void
rewind_run(Run *run)
{
    run->pos=0;
    if(run->file && BufFileSeek(run->file,0,0,SEEK_SET))
        GUARD_ERROR("failed to rewind owner spill");
}

void
run_take(Run *run,Adj *out,unsigned n)
{
    if(run->pos+n>run->count) GUARD_ERROR("owner spool exhausted");
    if(run->file) BufFileReadExact(run->file,out,n*sizeof(Adj));
    else memcpy(out,run->rows+run->pos,n*sizeof(Adj));
    run->pos+=n;
}

/* One ordered pass over group counts decides routing, then stream the
 * corresponding keys. The number of descriptors is bounded by type_dir. */
static void
flush_owner(Pool *xd,Pool *ds,PublishRoute publish,void *ctx,uint64 vid,
            Run *run,Group *g,unsigned ng,int fill)
{
    Route route={0};
    unsigned l=xd->meta.flags,stride=layouts[l].edge_width;
    unsigned i,j,nw=0,dirs=0,pos,si=0,di=0;
    uint64 used=16+8*ng+run->count*stride,rem=run->count;
    char slot[XD_BUDGET]={0};
    DenseGroup *groups=NULL;
    if(run->count<=3){
        route.n=run->count;
        memcpy(route.in,run->rows,route.n*sizeof(Adj));
        publish(ctx,vid,&route);
        return;
    }
    if(used>XD_BUDGET){
        Weight *weights=palloc(ng*sizeof(Weight));
        for(i=0;i<ng;i=j){
            uint64 bytes=0;
            for(j=i;j<ng && (g[j].td>>1)==(g[i].td>>1);j++)
                bytes+=8+g[j].n*stride;
            weights[nw++]=(Weight){i,j,bytes};
        }
        qsort(weights,nw,sizeof(Weight),compare_weight);
        for(i=0;i<nw && used>XD_BUDGET;i++){
            for(j=weights[i].start;j<weights[i].end;j++){
                g[j].dense=true;
                rem-=g[j].n;
                dirs++;
            }
            used-=weights[i].bytes;
        }
        pfree(weights);
        groups=palloc(dirs*sizeof(DenseGroup));
    }
    pos=16+8*(ng-dirs);
    rewind_run(run);
    for(i=0;i<ng;i++){
        if(g[i].dense){
            groups[di]=dense_build(ds,vid,g[i].td,run,g[i].n,fill);
            dense_verify(ds,vid,&groups[di++]);
        }else if(rem<=3){
            run_take(run,route.in+route.n,g[i].n);
            route.n+=g[i].n;
        }else{
            char *entry=slot+16+8*si++;
            s16(entry,g[i].td);
            s16(entry+2,pos);
            s16(entry+4,g[i].n);
            s16(entry+6,stride);
            for(j=0;j<g[i].n;j++){
                Adj a;
                run_take(run,&a,1);
                adj_pack(slot+pos,l,&a);
                pos+=stride;
            }
        }
    }
    if(run->pos!=run->count || di!=dirs) GUARD_ERROR("incomplete owner build");
    if(rem>3){
        if(pos!=used || si!=ng-dirs) GUARD_ERROR("invalid RXD build length");
        s64(slot,vid);
        s16(slot+10,si);
        s16(slot+12,rem);
        s16(slot+14,used);
        route.xd=pool_write(xd,slot,used);
    }
    if(dirs){
        route.dense=directory_write(ds,vid,groups,dirs);
        pfree(groups);
    }
    {
        Stream *stream=palloc0(sizeof(Stream));
        Stats stats={0};
        Adj a;
        rewind_run(run);
        stream_init(stream,xd,ds,vid,&route,0,2,&stats);
        while(stream_next(stream,&a)){
            Adj key;
            run_take(run,&key,1);
            if(adj_cmp(&key,&a)) GUARD_ERROR("key differs before publication");
        }
        if(run->pos!=run->count) GUARD_ERROR("incomplete adjacency before publication");
        stream_free(stream);
        pfree(stream);
    }
    publish(ctx,vid,&route);
    if(run->file){
        BufFileClose(run->file);
        run->file=NULL;
    }
}

void
edge_sort_finish(Tuplesortstate *sort,Pool *xd,Pool *ds,PublishRoute publish,void *ctx,uint64 roots)
{
    uint64 vid=0,seen=0,spilled=0;
    unsigned cap=32,ng=0,maxgroups=0;
    Group *groups=palloc(cap*sizeof(Group));
    Run run={.rows=palloc(SMALL_RUN*sizeof(Adj))};
    Adj last={0};
    Datum d;
    bool null;
    TuplesortInstrumentation stats;
    const char *policy=GetConfigOptionByName("pgadj.dense_fill",NULL,true);
    int fill=(!policy || !*policy) ? 90 : pg_strtoint32(policy);
    if(fill<50 || fill>100) GUARD_ERROR("dense_fill must be between 50 and 100");
    tuplesort_performsort(sort);
    while(tuplesort_getdatum(sort,true,false,&d,&null,NULL)){
        const char *q;
        uint64 owner;
        Adj a={0};
        CHECK_FOR_INTERRUPTS();
        if(null || VARSIZE_ANY_EXHDR(DatumGetPointer(d))!=32) GUARD_ERROR("invalid sorted key");
        q=VARDATA_ANY(DatumGetPointer(d));
        owner=pg_ntoh64(g64(q));
        if(run.count && owner!=vid){
            flush_owner(xd,ds,publish,ctx,vid,&run,groups,ng,fill);
            run.count=run.pos=0;
            ng=0;
        }
        vid=owner;
        a.td=pg_ntoh16(g16(q+8));
        a.neighbor=pg_ntoh64(g64(q+10));
        a.eid=pg_ntoh64(g64(q+18));
        ItemPointerSet(&a.root,pg_ntoh32(g32(q+26)),pg_ntoh16(g16(q+30)));
        if(run.count && adj_cmp(&last,&a)>=0) GUARD_ERROR("duplicate or unsorted index root");
        if(!ng || last.td!=a.td){
            if(ng>=65534) GUARD_ERROR("excess relationship groups");
            if(ng==cap){
                cap=Min(cap*2,65534);
                groups=repalloc(groups,cap*sizeof(Group));
            }
            groups[ng++]=(Group){.td=a.td};
            maxgroups=Max(maxgroups,ng);
        }
        groups[ng-1].n++;
        if(run.count==SMALL_RUN){
            run.file=BufFileCreateTemp(false);
            BufFileWrite(run.file,run.rows,SMALL_RUN*sizeof(Adj));
            spilled+=SMALL_RUN*sizeof(Adj);
        }
        if(run.file){
            BufFileWrite(run.file,&a,sizeof(Adj));
            spilled+=sizeof(Adj);
        }else run.rows[run.count]=a;
        run.count++;
        last=a;
        seen++;
    }
    if(run.count) flush_owner(xd,ds,publish,ctx,vid,&run,groups,ng,fill);
    if(seen!=roots*2) GUARD_ERROR("incomplete bidirectional build");
    tuplesort_get_stats(sort,&stats);
    elog(LOG,"pgadj sorted incidences=" UINT64_FORMAT " space=%s kb=" INT64_FORMAT
         " owner_buffer=%zu owner_spill=" UINT64_FORMAT " groups=%u fill=%d",
         seen,tuplesort_space_type_name(stats.spaceType),(int64)stats.spaceUsed,
         SMALL_RUN*sizeof(Adj),spilled,maxgroups,fill);
    tuplesort_end(sort);
    pfree(groups);
    pfree(run.rows);
}

static bool
match(unsigned td,int type,int dir)
{
    return (!type || (td>>1)==type) && (dir==2 || dir==(td&1));
}

void
stream_init(Stream *s,Pool *xd,Pool *ds,uint64 vid,Route *r,int type,int dir,Stats *stats)
{
    char slot[XD_BUDGET];
    unsigned l=xd->meta.flags,stride=layouts[l].edge_width;
    unsigned i,j,prev=0,si=0;
    bool dense_hit=false;
    /* Fresh storage need not be zeroed. On reuse the caller must first
     * release the preceding directory with stream_free(). No sparse item
     * is readable beyond ns. stream_rewind resets positions and started,
     * so stream_next opens a new Dense group before touching its leaf. */
    s->groups=NULL;
    s->ng=s->ns=0;
    s->ds=ds;
    s->vid=vid;
    s->stats=stats;
    r->groups=r->dirs=r->used=r->width=0;
    if(r->dense.block){
        unsigned count;
        s->groups=directory_read(ds,vid,r->dense,type,&count,stats);
        r->dirs=count;
        dense_hit=type && count;
        for(i=0;i<count;i++){
            unsigned td=s->groups[i].td;
            for(j=0;j<r->n;j++) if((r->in[j].td>>1)==(td>>1))
                GUARD_ERROR("type shared between Inline and Dense");
            if(match(td,type,dir)) s->groups[s->ng++]=s->groups[i];
        }
    }
    for(i=0;i<r->n;i++) if(match(r->in[i].td,type,dir)) s->sparse[s->ns++]=r->in[i];
    if(r->xd.block && !dense_hit){
        unsigned pos,used,ng,total;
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
        for(i=0;i<s->ng;i++){
            unsigned td=s->groups[i].td;
            while(si<ng && (g16(slot+16+8*si)>>1)<(td>>1)) si++;
            if(si<ng && (g16(slot+16+8*si)>>1)==(td>>1)) GUARD_ERROR("type shared between RXD and Dense");
        }
        i=0;
        if(type && ng>6){
            unsigned hi=ng;
            while(i<hi){
                unsigned m=(i+hi)/2;
                if(g16(slot+16+8*m)<2*type) i=m+1; else hi=m;
            }
        }
        for(;i<ng;i++){
            const char *h=slot+16+8*i;
            unsigned td=g16(h),start=g16(h+2),count=g16(h+4);
            if(type && (td>>1)>type) break;
            if(!match(td,type,dir)) continue;
            for(j=0;j<count;j++){
                Adj *a=&s->sparse[s->ns++];
                adj_unpack(slot+start+j*stride,l,xd->meta.marker,a);
                if(a->td!=td || (j && adj_cmp(a-1,a)>=0)) GUARD_ERROR("bad RXD edge or order");
            }
        }
    }
    stream_rewind(s,0);
}

/* The legacy diagnostic returns one JSON document. Bound it independently
 * of the SQL row stream used for high-degree traversal. */
Adj *
route_read(Pool *xd,Pool *ds,uint64 vid,Route *r,int type,int dir,unsigned *n)
{
    Stats stats={0};
    Stream *s=palloc0(sizeof(Stream));
    Adj *out,a;
    unsigned cap=128;
    stream_init(s,xd,ds,vid,r,type,dir,&stats);
    out=palloc(cap*sizeof(Adj));
    *n=0;
    while(stream_next(s,&a)){
        if(*n>=65536) GUARD_ERROR("diagnostic JSON too large; use pgadj.expand or dense_info");
        if(*n==cap){cap*=2;out=repalloc(out,cap*sizeof(Adj));}
        out[(*n)++]=a;
    }
    stream_free(s);
    pfree(s);
    return out;
}
