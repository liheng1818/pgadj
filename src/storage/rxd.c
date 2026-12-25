/* Static relationship routing. Temporary sort keys use network order so
 * PostgreSQL bytea ordering agrees with unsigned lexicographic key order. */
#include "rxd.h"
#include "port/pg_bswap.h"
#include "utils/builtins.h"
#include "utils/guc.h"

int dense_layout;

typedef struct Group {
    unsigned td;
    uint64 n;
    bool dense,packed;
} Group;

void
edge_sort_put(Tuplesortstate *sort,uint64 vid,Adj *e)
{
    union { uint64 align; char data[VARHDRSZ+40]; } key;
    char *q=key.data+VARHDRSZ;
    SET_VARSIZE(key.data,sizeof(key.data));
    s64(q,pg_hton64(vid));
    s16(q+8,pg_hton16(e->td));
    s64(q+10,pg_hton64(e->neighbor));
    s64(q+18,pg_hton64(e->eid));
    s32(q+26,pg_hton32(ItemPointerGetBlockNumber(&e->root)));
    s16(q+30,pg_hton16(ItemPointerGetOffsetNumber(&e->root)));
    memcpy(q+32,&e->prop,8);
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
    unsigned l=xd->meta.flags;
    unsigned i,j,nw=0,dirs=0,pos,si=0,di=0;
    uint64 used=16+8*ng,rem=run->count;
    uint64 topology=used+run->count*layouts[l].edge_width;
    unsigned inline_bytes=3*layouts[l].edge_width;
    bool fits;
    char slot[XD_SLOT_MAX]={0};
    DenseGroup *groups=NULL;
    for(i=0;i<ng;i++)
        used+=g[i].n*edge_stride(&xd->meta,g[i].td);
    if(used-16-8*ng<=inline_bytes){
        route.n=run->count;
        memcpy(route.in,run->rows,route.n*sizeof(Adj));
        publish(ctx,vid,&route);
        return;
    }
    /* A covered property must not force a medium-degree vertex into a
     * pair of mostly empty Dense leaves. Rank and promote using the same
     * topology budget as the compact layout, then size the actual slot. */
    if(topology>XD_BUDGET){
        Weight *weights=palloc(ng*sizeof(Weight));
        for(i=0;i<ng;i=j){
            uint64 bytes=0;
            for(j=i;j<ng && (g[j].td>>1)==(g[i].td>>1);j++)
                bytes+=8+g[j].n*layouts[l].edge_width;
            weights[nw++]=(Weight){i,j,bytes};
        }
        qsort(weights,nw,sizeof(Weight),compare_weight);
        for(i=0;i<nw && topology>XD_BUDGET;i++){
            for(j=weights[i].start;j<weights[i].end;j++){
                g[j].dense=true;
                rem-=g[j].n;
                used-=8+g[j].n*edge_stride(&xd->meta,g[j].td);
                dirs++;
            }
            topology-=weights[i].bytes;
        }
        pfree(weights);
        groups=palloc(dirs*sizeof(DenseGroup));
    }
    if(topology>XD_BUDGET || used>sizeof(slot)) GUARD_ERROR("RXD build budget exceeded");
    pos=16+8*(ng-dirs);
    fits=used-pos<=inline_bytes;
    rewind_run(run);
    for(i=0;i<ng;i++){
        if(g[i].dense){
            if(dense_layout && dirs==2 && !di && !(g[i].td&1) && i+1<ng &&
               g[i+1].dense && g[i+1].td==g[i].td+1 && g[i].packed==g[i+1].packed &&
               g[i].n+g[i+1].n<=(BLCKSZ-GRAPH_HEADER_BYTES-16)/
                   (g[i].packed ? 16 : edge_stride(&ds->meta,g[i].td))){
                dense_pair(ds,vid,g[i].td,run,g[i].n,g[i+1].n,g[i].packed,groups);
                i++;
                di=2;
                continue;
            }
            groups[di]=dense_build(ds,vid,g[i].td,run,g[i].n,fill,g[i].packed);
            dense_verify(ds,vid,&groups[di++]);
        }else if(fits){
            run_take(run,route.in+route.n,g[i].n);
            route.n+=g[i].n;
        }else{
            unsigned w=g[i].packed ? 8 : layouts[l].edge_width;
            unsigned stride=w+(covered(&xd->meta,g[i].td)?8:0);
            char *entry=slot+16+8*si++;
            s16(entry,g[i].td);
            s16(entry+2,pos);
            s16(entry+4,g[i].n);
            s16(entry+6,w);
            used-=g[i].n*(layouts[l].edge_width-w);
            for(j=0;j<g[i].n;j++){
                Adj a;
                run_take(run,&a,1);
                if(g[i].packed) short_pack(slot+pos+j*w,&a);
                else adj_pack(slot+pos+j*w,&xd->meta,&a);
                if(stride>w) memcpy(slot+pos+g[i].n*w+j*8,&a.prop,8);
            }
            pos+=g[i].n*stride;
        }
    }
    if(run->pos!=run->count || di!=dirs) GUARD_ERROR("incomplete owner build");
    if(!fits){
        if(pos!=used || si!=ng-dirs) GUARD_ERROR("invalid RXD build length");
        s64(slot,vid);
        s16(slot+10,si);
        s16(slot+12,rem);
        s16(slot+14,used);
        route.xd=pool_write(xd,slot,used);
    }
    if(dirs){
        if(dense_layout==2 && groups[0].first==groups[0].last &&
           (dirs==1 || (dirs==2 && groups[1].first==groups[0].first)))
            route.dense=(GraphRef){groups[0].first,DIRECT_SLOT,groups[0].td};
        else
            route.dense=directory_write(ds,vid,groups,dirs);
        pfree(groups);
    }
    {
        Stream *stream=palloc0(sizeof(Stream));
        Stats stats={.project=true};
        Adj a;
        rewind_run(run);
        stream_init(stream,xd,ds,vid,&route,0,2,&stats);
        while(stream_next(stream,&a)){
            Adj key;
            run_take(run,&key,1);
            if(adj_cmp(&key,&a) || key.prop!=a.prop) GUARD_ERROR("key differs before publication");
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
        if(null || VARSIZE_ANY_EXHDR(DatumGetPointer(d))!=40) GUARD_ERROR("invalid sorted key");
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
        memcpy(&a.prop,q+32,8);
        if(run.count && adj_cmp(&last,&a)>=0) GUARD_ERROR("duplicate or unsorted index root");
        if(!ng || last.td!=a.td){
            if(ng>=65534) GUARD_ERROR("excess relationship groups");
            if(ng==cap){
                cap=Min(cap*2,65534);
                groups=repalloc(groups,cap*sizeof(Group));
            }
            groups[ng++]=(Group){.td=a.td,.packed=covered(&xd->meta,a.td)};
            maxgroups=Max(maxgroups,ng);
        }
        if(!short_key_ok(&a)) groups[ng-1].packed=false;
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
    unsigned i,j;
    bool dense_hit=false;
    stats->node_visits++;
    if(r->xd.block) stats->xd_visits++;
    if(r->dense.block) stats->dense_visits++;
    /* Fresh storage need not be zeroed. On reuse the caller must first
     * release the preceding directory with stream_free(). No sparse item
     * is readable beyond ns. stream_rewind resets positions and started,
     * so stream_next opens a new Dense group before touching its leaf. */
    s->groups=NULL;
    s->preloaded=false;
    s->ng=s->ns=s->nruns=s->run_index=0;
    s->ds=ds;
    s->vid=vid;
    s->stats=stats;
    r->groups=r->dirs=r->used=r->width=0;
    if(r->dense.block){
        unsigned count;
        if(r->dense.slot==DIRECT_SLOT){
            unsigned td=r->dense.gen;
            if(td<2) GUARD_ERROR("invalid direct Dense tag");
            if(type && type!=(int)(td>>1)) count=0;
            else {
                dense_local(s,r->dense.block,td,dir,false);
                count=s->ng;
                s->ng=0;
            }
        }else
            s->groups=directory_read(ds,vid,r->dense,type,&count,stats);
        if(!s->preloaded && count==2 && s->groups[0].first && s->groups[0].first==s->groups[1].first){
            if(s->groups[0].last!=s->groups[0].first || s->groups[1].last!=s->groups[1].first)
                GUARD_ERROR("invalid shared leaf range");
            dense_local(s,s->groups[0].first,s->groups[0].td,dir,true);
            s->ng=0;
        }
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
        /* Validate every group descriptor, but never stage the whole slot.
         * Only materialize matching ranges. The page pointer must not
         * escape this bounded (<= 3 KiB) operation. No VM/heap access,
         * allocation, or other buffer acquisition under this lock. */
        static const char zero[XD_SLOT_MAX]={0};
        Buffer pin;
        unsigned width;
        const char *slot=pool_slot(xd,r->xd,vid,&pin,&width);
        unsigned l=xd->meta.flags;
        unsigned used=g16(slot+14),ng=g16(slot+10),total=g16(slot+12);
        unsigned pos=16+8*ng,prev=0,si=0,nitems=0,original=0;

        r->width=width;
        r->used=used;
        r->groups=ng;
        if(r->n || !total || !ng || pos>used || used>width ||
           pos+total*layouts[l].edge_width>XD_BUDGET || pool_width(used)!=width)
            GUARD_ERROR("invalid RXD length or group count");
        for(i=0;i<ng;i++){
            const char *h=slot+16+8*i;
            unsigned td=g16(h),count=g16(h+4);
            unsigned w=g16(h+6);
            bool inc=covered(&xd->meta,td);
            unsigned stride=w+(inc?8:0);
            nitems+=count;
            original+=count*(layouts[l].edge_width+(inc?8:0));
            if(nitems>total || td<2 || td<=prev || g16(h+2)!=pos || !count ||
               (w!=layouts[l].edge_width && !(inc && w==8)) ||
               count*stride>used-pos) GUARD_ERROR("invalid RXD group boundary or order");
            prev=td;
            while(si<s->ng && (s->groups[si].td>>1)<(td>>1)) si++;
            if(si<s->ng && (s->groups[si].td>>1)==(td>>1))
                GUARD_ERROR("type shared between RXD and Dense");
            if(match(td,type,dir)){
                const char *props=NULL;
                if(stats->project && inc){
                    props=slot+pos+count*w;
                    stats->property_decodes+=count;
                }
                if(stats->key_batches && w==8 && !s->ns){
                    /* Exact type matches at most OUT and IN. Dense routing
                     * is exclusive per type, so the leaf scratch is free. */
                    unsigned ix=s->nruns++;
                    unsigned first=ix ? s->runs[0].n : 0;
                    if(ix>=2 || s->ng || first+count>lengthof(s->sparse))
                        GUARD_ERROR("invalid direct RXD run");
                    s->runs[ix].td=td;
                    s->runs[ix].first=first;
                    s->runs[ix].n=count;
                    memcpy(s->cursor.words+first,slot+pos,count*8);
                    stats->packed_keys+=count;
                }else{
                    /* Two directions can use different encodings. Restore
                     * the first run before appending a full-width second. */
                    if(s->nruns){
                        if(s->nruns!=1) GUARD_ERROR("invalid mixed runs");
                        s->ns=s->runs[0].n;
                        short_group((char *)s->cursor.words,xd->meta.marker,
                                    s->runs[0].td,s->ns,NULL,s->sparse);
                        s->nruns=0;
                    }
                    if(w==8){
                        short_group(slot+pos,xd->meta.marker,td,count,props,s->sparse+s->ns);
                        stats->packed_keys+=count;
                    }else adj_unpack_group(slot+pos,l,xd->meta.marker,td,count,props,s->sparse+s->ns);
                    s->ns+=count;
                }
            }
            pos+=stride*count;
        }
        if(pos!=used || nitems!=total || original<=3*layouts[l].edge_width) GUARD_ERROR("RXD payload size mismatch");
        if(memcmp(slot+used,zero,width-used)) GUARD_ERROR("nonzero RXD padding");
        UnlockReleaseBuffer(pin);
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

/* Incremental publication uses the identical sparse/dense encoder and
 * verifier as bulk loading. Input contains one sorted incidence list. */
void
pack_owner(Pool *xd,Pool *ds,uint64 vid,Adj *rows,unsigned n,PublishRoute cb,void *arg)
{
    Run run={.rows=rows,.count=n};
    Group *g;
    unsigned ng=0;
    Route empty={0};
    if(!n){cb(arg,vid,&empty);return;}
    g=palloc0(sizeof(Group)*Min(65535U,n));
    for(unsigned i=0;i<n;i++){
        if(i && adj_cmp(rows+i-1,rows+i)>=0) GUARD_ERROR("invalid owner order");
        if(!i || rows[i-1].td!=rows[i].td){
            g[ng].td=rows[i].td;
            g[ng].packed=covered(&xd->meta,rows[i].td);
            ng++;
        }
        if(!short_key_ok(rows+i)) g[ng-1].packed=false;
        g[ng-1].n++;
    }
    flush_owner(xd,ds,cb,arg,vid,&run,g,ng,90);
    pfree(g);
}
