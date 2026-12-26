/* Incremental maintenance. Small writers take shared graph gates, heap
 * row locks and ordered endpoint locks. Only the binding
 * index callback can publish a replacement root. A HOT update has none. */
#include "utils/jsonb.h"
#include "program.h"
#include "executor/instrument.h"
#include "utils/memutils.h"
#include "catalog/pg_class.h"
#include "access/stratnum.h"
#include "storage/lmgr.h"
#include "common/hashfn.h"
#include "utils/fmgrprotos.h"

typedef struct KChange {
    struct KChange *next;
    Adj edge;
    bool remove;
} KChange;
typedef struct KOwner {
    uint64 vid;
    KChange *changes;
    ItemPointerData tid;
    int label;
    bool vertex,deleted;
} KOwner;
typedef struct KWrite {
    MemoryContext ctx;
    Oid v,e,vi,ei,node,xd,ds,target;
    int64 graph,gen;
    int mode; /* 1 insert, 2 update, 3 delete */
    AttrNumber updated;
    uint16 keep;
    int64 roots,arcs;
    GInfo *profile;
    CoverChange *bulk;
    unsigned capacity;
    HTAB *owners;
} KWrite;
static KWrite *k_active;

/* Cache only fixed, fully qualified commands. SPI performs dependency
 * invalidation. Graph identities and snapshots are never cached here. */
static int
k_command(int which,const char *sql,int n,Oid *types,Datum *args)
{
    static SPIPlanPtr plans[3];
    if(!plans[which]){
        SPIPlanPtr plan=SPI_prepare(sql,n,types);
        if(!plan || SPI_keepplan(plan)) GUARD_ERROR("maintenance plan");
        plans[which]=plan;
    }
    return SPI_execute_plan(plans[which],args,NULL,false,0);
}

static KOwner *
k_owner(KWrite *w,int64 id)
{
    bool found;
    KOwner *row;
    if(id<=0) GUARD_ERROR("invalid mutation key");
    row=hash_search(w->owners,&id,HASH_ENTER,&found);
    if(!found){
        memset(row,0,sizeof(*row));
        row->vid=id;
    }
    return row;
}

static void
k_change(KWrite *w,int64 src,int64 dst,int64 eid,int type,ItemPointer tid,int64 prop)
{
    if(eid<=0 || type<1 || type>32767) GUARD_ERROR("invalid relationship key");
    for(int j=0;j<2;j++){
        KOwner *o=k_owner(w,j?dst:src);
        KChange *d=MemoryContextAllocZero(w->ctx,sizeof(*d));
        d->edge.neighbor=j?src:dst;
        d->edge.eid=eid;
        d->edge.td=(type<<1)|j;
        d->edge.prop=prop;
        if(tid) d->edge.root=*tid;
        else d->remove=true;
        d->next=o->changes;
        o->changes=d;
    }
}
bool
pgadj_capture(Relation i,Relation heap,Datum *v,bool *nulls,ItemPointer tid)
{
    KWrite *w=k_active;
    bool vertex;
    if(!w || w->target!=RelationGetRelid(heap) || w->mode==3) return false;
    vertex=w->target==w->v;
    if((vertex?w->vi:w->ei)!=RelationGetRelid(i)) return false;
    check_tid(tid);
    for(int k=0;k<(vertex?2:4);k++) if(nulls[k]) GUARD_ERROR("null graph key");
    if(vertex){
        KOwner *o;
        if(w->bulk){
            int64 id=DatumGetInt64(v[0]);
            if(id<=0 || w->roots>=w->capacity) GUARD_ERROR("bad batch key");
            w->bulk[w->roots++]=(CoverChange){.vid=id,.tid=*tid};
            return true;
        }
        o=k_owner(w,DatumGetInt64(v[0]));
        if(o->vertex) GUARD_ERROR("duplicate vertex write");
        o->vertex=true;o->tid=*tid;o->label=DatumGetInt32(v[1]);
        if(o->label<1 || o->label>65535) GUARD_ERROR("invalid vertex label");
    }else
        k_change(w,DatumGetInt64(v[0]),DatumGetInt64(v[1]),DatumGetInt64(v[2]),
                 DatumGetInt32(v[3]),tid,
                 i->rd_index->indnatts>4 && !nulls[4]?DatumGetInt64(v[4]):PROP_ESCAPE);
    w->roots++;
    return true;
}

PG_FUNCTION_INFO_V1(pgadj_writing);
Datum pgadj_writing(PG_FUNCTION_ARGS)
{
    PG_RETURN_BOOL(k_active && k_active->target==PG_GETARG_OID(0) &&
                   k_active->mode==PG_GETARG_INT32(1));
}

typedef struct KBuild {
    Builder builder;
    KWrite *w;
    Pool xd,ds;
    RxdRetireBatch retired;
    KOwner *owner;
    Record record;
    GraphRef old_xd,old_dir;
    Relation vi;
    Datum *vids,*images;
    unsigned pending;
} KBuild;

/* Each VID appears once in the owner hash. Serialize the first insertion
 * with the existing generation lock, without indexing the history twice. */
#define PUBLISH_MAX 2048
static void
k_flush(KBuild *k)
{
    Oid types[]={INT8OID,INT8ARRAYOID,BYTEAARRAYOID};
    Datum vals[3];
    unsigned n=k->pending;
    if(!n) return;
    vals[0]=Int64GetDatum(k->w->gen);
    vals[1]=PointerGetDatum(construct_array(k->vids,n,INT8OID,8,FLOAT8PASSBYVAL,TYPALIGN_DOUBLE));
    vals[2]=PointerGetDatum(construct_array(k->images,n,BYTEAOID,-1,false,TYPALIGN_INT));
    if(SPI_execute_with_args(
        "WITH batch AS MATERIALIZED (SELECT unnest($2) vid,unnest($3) image), "
        "changed AS (UPDATE pgadj.slot_history h SET image=b.image FROM batch b "
        "WHERE h.gen=$1 AND h.vid=b.vid RETURNING h.vid), "
        "added AS (INSERT INTO pgadj.slot_history SELECT $1,b.vid,b.image FROM batch b "
        "WHERE NOT EXISTS(SELECT 1 FROM changed c WHERE c.vid=b.vid) RETURNING vid) "
        "SELECT vid FROM changed UNION ALL SELECT vid FROM added",
        3,types,vals,NULL,false,0)!=SPI_OK_SELECT || SPI_processed!=n)
        GUARD_ERROR("invalid batch publication");
    SPI_freetuptable(SPI_tuptable);
    for(unsigned i=0;i<n;i++) pfree(DatumGetPointer(k->images[i]));
    k->pending=0;
}

static void
k_publish(void *arg,uint64 vid,Route *route)
{
    KBuild *k=arg;
    Builder *ctx=&k->builder;
    GraphHeader *m=&ctx->meta;
    unsigned width=layouts[m->flags].node_width;
    Address a=address(m->flags,vid);
    int len=k->owner->deleted?2:(route->n?width-14:18);
    bytea *image=MemoryContextAllocZero(k->images?k->w->ctx:CurrentMemoryContext,VARHDRSZ+len);
    char *out=VARDATA(image),raw[104]={0},*r=raw;
    Oid types[]={INT8OID,INT8OID,BYTEAOID};
    Datum vals[]={Int64GetDatum(k->w->gen),Int64GetDatum(vid),PointerGetDatum(image)};
    Buffer buf;
    Page p;
    if(k->w->target==k->w->e){
        pool_unlink(&k->xd,k->old_xd,route->xd,vid);
        pool_unlink(&k->ds,k->old_dir,route->dense,vid);
    }
    SET_VARSIZE(image,VARHDRSZ+len);
    if(!k->owner->deleted){
        unsigned pos=X1_BYTES,end=width;
        s16(out,k->record.label);
        set_ref(r+16,route->xd);
        set_ref(r+24,route->dense);
        for(unsigned j=0;j<route->n;j++){
            Adj *edge=route->in+j;
            if(route->xd.block || pos+edge_stride(m,edge->td)>end)
                GUARD_ERROR("mutation overflow in inline record");
            adj_pack(r+pos,m,edge);
            pos+=layouts[m->flags].edge_width;
            if(covered(m,edge->td)){end-=8;s64(r+end,edge->prop);}
        }
        memcpy(out+2,r+16,len-2);
    }
    /* The only in-place change is an idempotent hint. Precommit readers
     * see the old version even if the backend dies after WAL insertion. */
    buf=ReadBuffer(ctx->store,a.blk);
    LockBuffer(buf,BUFFER_LOCK_EXCLUSIVE);
    p=BufferGetPage(buf);
    if(!node_identity(p,m,a.blk,k->w->v)) GUARD_ERROR("invalid NODE owner");
    if(!(OCTET(p,CHANGED_POS,a)&OBIT(a))){
        GenericXLogState *log=GenericXLogStart(ctx->store);
        p=GenericXLogRegisterBuffer(log,buf,0);
        OCTET(p,CHANGED_POS,a)|=OBIT(a);
        GenericXLogFinish(log);
    }
    UnlockReleaseBuffer(buf);
    if(k->images){
        unsigned i=k->pending++;
        k->vids[i]=Int64GetDatum(vid);
        k->images[i]=PointerGetDatum(image);
        if(k->pending==PUBLISH_MAX) k_flush(k);
        return;
    }
    if(k_command(1,"UPDATE pgadj.slot_history SET image=$3 WHERE gen=$1 AND vid=$2",
                 3,types,vals)!=SPI_OK_UPDATE || SPI_processed>1)
        GUARD_ERROR("invalid slot history");
    if(!SPI_processed && k_command(2,"INSERT INTO pgadj.slot_history VALUES ($1,$2,$3)",
                                    3,types,vals)!=SPI_OK_INSERT)
        GUARD_ERROR("cannot publish graph change");
}

/* Shrinking an XD group or replacing its TIDs cannot require promotion.
 * Never rewrite a hub's unrelated Dense trees for such a change. */
static void
k_publish_sparse(void *arg,uint64 vid,Route *sparse)
{
    KBuild *k=arg;
    if(sparse->dense.block) GUARD_ERROR("unexpected sparse promotion on update");
    sparse->dense=k->record.route.dense;
    k_publish(k,vid,sparse);
}

static bool
k_sparse_update(KBuild *k,KOwner *o,Route *route)
{
    Route part=*route;
    Stats stats={.project=true,.filter_dir=2};
    Stream *s;
    unsigned edits=0,n=0;
    bool *used;
    if(!part.xd.block && !part.n) return false;
    part.dense=(GraphRef){0};
    s=palloc(sizeof(Stream));
    stream_init(s,&k->xd,&k->ds,o->vid,&part,0,2,&stats);
    k->w->arcs+=s->ns;
    used=palloc0_array(bool,s->ns);
    for(KChange *c=o->changes;c;c=c->next){
        Adj *d=&c->edge;
        unsigned j=0;
        while(j<s->ns && (s->sparse[j].td!=d->td || s->sparse[j].eid!=d->eid)) j++;
        if(j==s->ns) return false; /* No durable change before full validation. */
        if(used[j] || s->sparse[j].neighbor!=d->neighbor) GUARD_ERROR("wrong sparse endpoint");
        used[j]=true;
        if(!c->remove){
            s->sparse[j]=*d;
            if(!covered(&k->xd.meta,d->td)) s->sparse[j].prop=PROP_ESCAPE;
        }
        edits++;
    }
    for(unsigned j=0;j<s->ns;j++)
        if(k->w->mode!=3 || !used[j]) s->sparse[n++]=s->sparse[j];
    if(k->w->profile) k->w->profile->sparse_edits+=edits;
    pack_owner(&k->xd,&k->ds,o->vid,s->sparse,n,k_publish_sparse,k);
    return true;
}

static int
k_compare(const void *a,const void *b)
{
    return adj_cmp((Adj *)a,(Adj *)b);
}

static bool
k_dense_batch(KBuild *k,KOwner *o,Route *route)
{
    unsigned n=0;
    Adj *a=&o->changes->edge;
    for(KChange *d=o->changes;d;d=d->next){
        if(++n>4096) return false;
        check_id(k->ds.meta.flags,d->edge.eid);
    }
    if(n>1){
        unsigned i=0;
        a=palloc_array(Adj,n);
        for(KChange *d=o->changes;d;d=d->next) a[i++]=d->edge;
        qsort(a,n,sizeof(Adj),k_compare);
    }
    if(!dense_edit(&k->ds,o->vid,route,a,n,k->w->mode,&k->w->arcs)) return false;
    if(k->w->profile) k->w->profile->dense_edits+=n;
    return true;
}

static void
k_apply_owner(KBuild *k,KOwner *o)
{
    KWrite *w=k->w;
    Builder *ctx=&k->builder;
    GraphHeader *m=&ctx->meta;
    Address a=address(m->flags,o->vid);
    PGAlignedBlock scratch;
    Buffer b;
    Stats stats={.project=true,.filter_dir=2};
    Record *rec=&k->record;
    Route *route=&rec->route;
    bool present;
    if(o->vid>m->marker) GUARD_ERROR("VID outside reserved NODE range");
    if(o->vertex && w->mode==2){
        invalidate_cover(ctx->store,k->vi,m,o->vid,o->tid,w->keep);
        return;
    }
    memset(rec,0,sizeof(*rec));
    k->owner=o;
    b=ReadBuffer(ctx->store,a.blk);
    LockBuffer(b,BUFFER_LOCK_SHARE);
    if(!node_identity(BufferGetPage(b),m,a.blk,w->v)) GUARD_ERROR("bad NODE page");
    present=decode(k_view(b,a,o->vid,&scratch),a,m->flags,rec,route,&stats);
    k->old_xd=route->xd;
    k->old_dir=route->dense;
    UnlockReleaseBuffer(b);
    if(o->vertex && w->mode==1){
        if(present) GUARD_ERROR("vertex already present");
    }else if(!present) GUARD_ERROR("missing vertex or relationship endpoint");
    if(o->vertex){
        if(o->deleted){
            if(route->n || route->xd.block || route->dense.block)
                ereport(ERROR,(errcode(ERRCODE_FOREIGN_KEY_VIOLATION),errmsg("pgadj: vertex still has relationships")));
        }else{
            if(present && rec->label!=o->label) GUARD_ERROR("label changed during property update");
            rec->root=o->tid;rec->label=o->label;
            invalidate_cover(ctx->store,k->vi,m,o->vid,o->tid,0);
        }
        k_publish(k,o->vid,route);
    }else if(w->mode!=1 && o->changes && route->n &&
             !route->xd.block && !route->dense.block){
        /* Most neighbors of a modified hub have only inline incidences.
         * Replacing the TID or deleting an edge preserves encoded order
         * and cannot force a promotion. No stream or hash table needed. */
        unsigned seen=0,n=0;
        for(KChange *c=o->changes;c;c=c->next){
            Adj *d=&c->edge;
            unsigned j=0;
            while(j<route->n && (route->in[j].td!=d->td || route->in[j].eid!=d->eid)) j++;
            if(j==route->n || route->in[j].neighbor!=d->neighbor || (seen&(1U<<j)))
                GUARD_ERROR("missing or duplicate inline incidence");
            seen|=1U<<j;
            if(!c->remove){
                route->in[j]=*d;
                if(!covered(m,d->td)) route->in[j].prop=PROP_ESCAPE;
            }
        }
        w->arcs+=route->n;
        if(w->mode==3){
            for(unsigned j=0;j<route->n;j++)
                if(!(seen&(1U<<j))) route->in[n++]=route->in[j];
            route->n=n;
        }
        k_publish(k,o->vid,route);
    }else if(w->mode!=1 && o->changes && route->dense.block &&
             k_sparse_update(k,o,route)){
        return;
    }else if(o->changes && route->dense.block && k_dense_batch(k,o,route)){
        k_publish(k,o->vid,route);
    }else{
        HASHCTL ctrl={.keysize=2*sizeof(uint64),.entrysize=2*sizeof(uint64),.hcxt=CurrentMemoryContext};
        HTAB *drop=hash_create("replaced graph edges",16,&ctrl,HASH_BLOBS|HASH_ELEM|HASH_CONTEXT);
        Stream *s=palloc0(sizeof(Stream));
        Adj edge,*items;
        unsigned n=0,capacity=32;
        items=palloc(capacity*sizeof(Adj));
        for(KChange *d=o->changes;d;d=d->next){
            uint64 key[2]={d->edge.eid,d->edge.td};
            bool exists;
            check_id(m->flags,d->edge.eid);
            if(w->mode!=1){
                hash_search(drop,key,HASH_ENTER,&exists);
                if(exists) GUARD_ERROR("duplicate relationship change");
            }
            if(!d->remove){
                if(n==capacity){capacity*=2;items=repalloc_array(items,Adj,capacity);}
                /* Noncovered types use the heap, even when the same physical
                 * column is covered for a different type in this binding. */
                if(!covered(m,d->edge.td)) d->edge.prop=PROP_ESCAPE;
                items[n++]=d->edge;
            }
        }
        stream_init(s,&k->xd,&k->ds,o->vid,route,0,2,&stats);
        while(stream_next(s,&edge)){
            uint64 key[2]={edge.eid,edge.td};
            CHECK_FOR_INTERRUPTS();
            w->arcs++;
            if(w->mode!=1 && hash_search(drop,key,HASH_REMOVE,NULL)) continue;
            if(n==capacity){capacity*=2;items=repalloc_array(items,Adj,capacity);}
            items[n++]=edge;
        }
        stream_free(s);
        if(hash_get_num_entries(drop)) GUARD_ERROR("missing reverse incidence");
        qsort(items,n,sizeof(Adj),k_compare);
        if(route->dense.block) dense_unlink_tree(&k->ds,o->vid,route->dense);
        pack_owner(&k->xd,&k->ds,o->vid,items,n,k_publish,k);
    }
}

static int
k_cover_order(const void *left,const void *right)
{
    const CoverChange *a=left,*b=right;
    return a->vid<b->vid?-1:a->vid>b->vid;
}

static void
k_cover_pages(KBuild *k)
{
    KWrite *w=k->w;
    Builder *ctx=&k->builder;
    CoverChange *changes=w->bulk;
    unsigned n=w->roots;
    bool ordered=true;
    for(unsigned i=0;i<n;i++){
        if(changes[i].vid>ctx->meta.marker) GUARD_ERROR("unreserved vertex");
        changes[i].keep=w->keep;
        if(i && changes[i-1].vid>=changes[i].vid) ordered=false;
    }
    if(!ordered) qsort(changes,n,sizeof(CoverChange),k_cover_order);
    /* Group by TID log page as well as NODE page. Publish a contiguous
     * log span before exposing any of its pointers. The per-row heap
     * locks stabilize the candidate; concurrent hint changes are preserved. */
    LockPage(k->vi,1,ExclusiveLock);
    for(unsigned start=0;start<n;){
        unsigned stop=Min(n,start+LOC_CAP*4);
        Locator *old=palloc_array(Locator,stop-start);
        uint64 base=0;
        CHECK_FOR_INTERRUPTS();
        for(unsigned j=start;j<stop;){
            Address a=address(ctx->meta.flags,changes[j].vid);
            Buffer b=ReadBuffer(ctx->store,a.blk);
            Page p;
            LockBuffer(b,BUFFER_LOCK_SHARE);
            p=BufferGetPage(b);
            if(!node_identity(p,&ctx->meta,a.blk,w->v)) GUARD_ERROR("invalid NODE batch");
            do{
                if(j && changes[j-1].vid>=changes[j].vid) GUARD_ERROR("duplicate batch root");
                changes[j].off=a.off;
                old[j-start]=previous_cover(p+a.off,&changes[j]);
                j++;
            }while(j<stop && (a=address(ctx->meta.flags,changes[j].vid)).blk==BufferGetBlockNumber(b));
            UnlockReleaseBuffer(b);
        }
        for(unsigned j=start;j<stop;){
            unsigned taken;
            uint64 link=append_locators(k->vi,w->gen,old+j-start,stop-j,&taken);
            if(j==start) base=link;
            if(!taken || link!=base+j-start) GUARD_ERROR("invalid TID batch span");
            j+=taken;
        }
        pfree(old);
        for(unsigned j=start;j<stop;){
            BlockNumber blk=address(ctx->meta.flags,changes[j].vid).blk;
            GenericXLogState *wal=GenericXLogStart(ctx->store);
            Buffer b=ReadBuffer(ctx->store,blk);
            Page p;
            LockBuffer(b,BUFFER_LOCK_EXCLUSIVE);
            p=GenericXLogRegisterBuffer(wal,b,0);
            do{
                CoverChange *c=changes+j;
                ItemPointerData tid=c->tid;
                tid.ip_posid|=PGADJ_DIRTY|c->keep;
                memcpy(p+c->off,&tid,6);
                s64(p+c->off+8,(base+j-start)|c->packed);
                j++;
            }while(j<stop && address(ctx->meta.flags,changes[j].vid).blk==blk);
            GenericXLogFinish(wal);
            UnlockReleaseBuffer(b);
        }
        start=stop;
    }
    UnlockPage(k->vi,1,ExclusiveLock);
    pfree(changes);
}

static void
k_finish(KWrite *w)
{
    KBuild k={.w=w};
    Builder *ctx=&k.builder;
    HASH_SEQ_STATUS seq;
    KOwner *o;
    MemoryContext work,prev;
    if(w->bulk?!w->roots:!hash_get_num_entries(w->owners)) return;
    ctx->store=open_part(w->node,NODE,RowExclusiveLock);
    ctx->meta=check_page(ctx->store,0,w->graph,w->gen,NODE,InvalidOid);
    k.vi=index_open(w->vi,RowExclusiveLock);
    if(w->target==w->v && w->mode==2){
        /* vset constructs one assignment and managed heaps forbid user
         * triggers/rules. Stored generated columns may depend on any input.
         * Use binding attnums, never model names or query-specific keys. */
        Relation rel=table_open(w->v,NoLock);
        TupleDesc desc=RelationGetDescr(rel);
        Form_pg_index idx=k.vi->rd_index;
        int start=2+(ctx->meta.vertex_attr!=0);
        if(idx->indnatts!=start && idx->indnatts!=start+3)
            GUARD_ERROR("unexpected vertex binding keys");
        for(int i=2;i<idx->indnatts;i++){
            AttrNumber att=idx->indkey.values[i];
            if(att<=0 || att>desc->natts) GUARD_ERROR("invalid vertex binding column");
            if(att==w->updated || TupleDescAttr(desc,att-1)->attgenerated) continue;
            w->keep|=i<start ? KEEP_SCALAR : (KEEP_NUMBER<<(i-start));
        }
        table_close(rel,NoLock);
        if(w->bulk){
            k_cover_pages(&k);
            index_close(k.vi,NoLock);
            relation_close(ctx->store,NoLock);
            return;
        }
    }
    if(w->target==w->e){
        /* Endpoint locks protect publication. RXD serializes extension
         * only, while Dense also reserves consecutive block ranges. */
        pool_open(&k.xd,w->xd,RXD,&ctx->meta,false);
        pool_open(&k.ds,w->ds,DENSE,&ctx->meta,false);
        k.xd.live=k.ds.live=true;
        k.xd.retire=&k.retired;
    }
    if(hash_get_num_entries(w->owners)>=16 && (w->target==w->e || w->mode!=2)){
        k.vids=palloc_array(Datum,PUBLISH_MAX);
        k.images=palloc_array(Datum,PUBLISH_MAX);
    }
    work=AllocSetContextCreate(CurrentMemoryContext,"pgadj dirty owner",ALLOCSET_DEFAULT_SIZES);
    hash_seq_init(&seq,w->owners);
    while((o=hash_seq_search(&seq))){
        CHECK_FOR_INTERRUPTS();
        prev=MemoryContextSwitchTo(work);
        k_apply_owner(&k,o);
        MemoryContextSwitchTo(prev);
        MemoryContextReset(work);
    }
    k_flush(&k);
    if(w->target==w->e) rxd_flush_retired(&k.xd);
    MemoryContextDelete(work);
    index_close(k.vi,NoLock);
    if(w->target==w->e){
        relation_close(k.xd.r,NoLock);
        relation_close(k.ds.r,NoLock);
    }
    relation_close(ctx->store,NoLock);
}

static Datum
k_row(uint64 i,int j)
{
    bool null;
    Datum v=SPI_getbinval(SPI_tuptable->vals[i],SPI_tuptable->tupdesc,j,&null);
    if(null) GUARD_ERROR("unexpected null graph key");
    return v;
}

/* Fixed operations only. The caller supplies data, never an SQL command.
 * The SQL wrapper obtains the per-graph writer gate before its fresh
 * READ COMMITTED snapshot. Preserve the AM guard on every error path. */
PG_FUNCTION_INFO_V1(pgadj_mutate);
/* The 64-bit advisory namespace is distinct from the two-key graph gate.
 * Ordering is by VID. A hash collision can at worst serialize writers. */
static int
k_vid_cmp(const void *x,const void *y)
{
    int64 a=*(const int64 *)x,b=*(const int64 *)y;
    return a<b?-1:a>b;
}

static void
k_endpoints(KWrite *w,int n)
{
    HASH_SEQ_STATUS seq;
    KOwner *o;
    int i=0;
    int64 *ids=palloc_array(int64,n);
    if(w->bulk){
        for(i=0;i<n;i++) ids[i]=w->bulk[i].vid;
    }else{
        hash_seq_init(&seq,w->owners);
        while((o=hash_seq_search(&seq))) ids[i++]=o->vid;
    }
    qsort(ids,n,sizeof(int64),k_vid_cmp);
    for(i=0;i<n;i++)
        DirectFunctionCall1(pg_advisory_xact_lock_int8,
                            Int64GetDatum(hash_combine64((uint64)w->gen,ids[i])));
    pfree(ids);
}

static bool
k_interval(ArrayType *ids,int n)
{
    const int64 *a;
    if(n<8 || ARR_NDIM(ids)!=1 || ARR_HASNULL(ids) || ARR_LBOUND(ids)[0]!=1)
        return false;
    a=(int64 *)ARR_DATA_PTR(ids);
    if(a[0]<=0 || a[0]>PG_INT64_MAX-n) return false;
    for(int i=1;i<n;i++) if(a[i]!=a[0]+i) return false;
    return true;
}

static Datum
k_mutate(FunctionCallInfo fcinfo,ArrayType *typed,GDml *binding)
{
    KWrite w={.ctx=CurrentMemoryContext};
    HASHCTL ht={.keysize=sizeof(uint64),.entrysize=sizeof(KOwner),.hcxt=CurrentMemoryContext};
    char *op,*query,*table;
    bool vertex;
    Oid types[]={TEXTARRAYOID,TEXTOID};
    Datum vals[]={0,0};
    char nulls[]="  ";
    Relation heap;
    int64 changed,owners;
    char *summary;
    Oid gt=TEXTOID;
    Datum g;
    GInfo *profile=binding?binding->profile:NULL;
    volatile uint64 wal=0;
    instr_time start;
    volatile bool shared=false;
    ArrayType *ids=NULL;
    int nkeys=0;
    w.profile=profile;
    admin_only();
    if(k_active || PG_ARGISNULL(0) || PG_ARGISNULL(1) || IsolationUsesXactSnapshot())
        ereport(ERROR,(errcode(ERRCODE_INVALID_TRANSACTION_STATE),
                       errmsg("pgadj: writes require READ COMMITTED and a graph name")));
    g=PG_GETARG_DATUM(0);
    op=text_to_cstring(PG_GETARG_TEXT_PP(1));
    vertex=op[0]=='v';
    if(!vertex && op[0]!='e') GUARD_ERROR("expected vertex or edge operation");
    w.mode=!strcmp(op+1,"insert")?1:!strcmp(op+1,"set")?2:!strcmp(op+1,"delete")?3:0;
    if(!w.mode) GUARD_ERROR("invalid graph operation");
    if(w.mode!=1 && !PG_ARGISNULL(2)){
        ids=PG_GETARG_ARRAYTYPE_P(2);
        nkeys=ArrayGetNItems(ARR_NDIM(ids),ARR_DIMS(ids));
        shared=vertex?(w.mode==2 && nkeys<=32):nkeys<=32;
        if(vertex && w.mode==2 && nkeys>1){
            w.capacity=nkeys;
            w.bulk=palloc_array(CoverChange,nkeys);
        }
    }
    /* Staged imports supply explicit IDs. Serialize those with all native
     * allocators, including single-page staging tables. */
    if(SPI_connect()!=SPI_OK_CONNECT) elog(ERROR,"cannot connect to SPI");
    /* Bound Cypher commands already hold the graph gate. Do not try
     * to upgrade it based on the size of an individual property batch. */
    if(binding) shared=binding->prelocked;
    else if(SPI_execute_with_args(shared?
                             "SELECT pg_catalog.pg_advisory_xact_lock_shared(1415009,pg_catalog.hashtext($1))":
                             "SELECT pg_catalog.pg_advisory_xact_lock(1415009,pg_catalog.hashtext($1))",
                              1,&gt,&g,NULL,false,0)!=SPI_OK_SELECT) GUARD_ERROR("writer gate");
    /* A single Cypher command holds both heap locks throughout. Reuse
     * only identities, never heap slots, page images or snapshots. */
    {
        GDml local={0};
        if(!binding || !binding->ready){
            PushActiveSnapshot(GetTransactionSnapshot());
            pgadj_write_binding(g,&local);
            PopActiveSnapshot();
            if(binding) *binding=local;
        }else local=*binding;
        w.v=local.v;w.e=local.e;w.vi=local.vi;w.ei=local.ei;
        w.node=local.node;w.xd=local.xd;w.ds=local.ds;
        w.graph=local.graph;w.gen=local.gen;
    }
    w.owners=hash_create("pgadj dirty owners",64,&ht,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    w.target=vertex?w.v:w.e;
    heap=table_open(w.target,RowExclusiveLock);
    if(heap->rd_rel->relhasrules || !heap->trigdesc || heap->trigdesc->numtriggers!=1)
        GUARD_ERROR("managed DML requires heaps without user triggers or rewrite rules");
    table=quote_qualified_identifier(get_namespace_name(RelationGetNamespace(heap)),RelationGetRelationName(heap));
    if(typed){
        Oid rowtype=heap->rd_rel->reltype;
        if(w.mode!=1 || ARR_ELEMTYPE(typed)!=rowtype) GUARD_ERROR("unexpected write row type");
        types[0]=get_array_type(rowtype);
        vals[0]=PointerGetDatum(typed);
        nulls[1]='n';
        query=psprintf("INSERT INTO %s OVERRIDING SYSTEM VALUE SELECT * FROM pg_catalog.unnest($1)",table);
    }else if(w.mode==1){
        Relation stage;
        StringInfoData cols;
        if(PG_ARGISNULL(5)) GUARD_ERROR("insert requires temporary table");
        stage=table_open(PG_GETARG_OID(5),AccessShareLock);
        if(!isTempNamespace(RelationGetNamespace(stage)) || stage->rd_rel->relkind!=RELKIND_RELATION)
            GUARD_ERROR("expected session temporary table");
        /* Advance the allocator under the exclusive gate. Never move it
         * backwards, even if the highest row was deleted or rolled back. */
        {
            char *seq=psprintf("%s_" INT64_FORMAT,vertex?"vid":"eid",w.gen);
            char *name=psprintf("pgadj.%s",seq);
            char *src=quote_qualified_identifier(get_namespace_name(RelationGetNamespace(stage)),
                                                 RelationGetRelationName(stage));
            char *sync=psprintf("SELECT setval('%s'::regclass,top,true) "
                                 "FROM (SELECT max(%s) top FROM ONLY %s) t "
                                 "WHERE top>coalesce(pg_sequence_last_value('%s'::regclass),0)",
                                 name,vertex?"vid":"eid",src,name);
            if(OidIsValid(get_relname_relid(seq,get_namespace_oid("pgadj",false))) &&
               SPI_execute(sync,false,1)!=SPI_OK_SELECT) GUARD_ERROR("ID sequence advance failed");
        }
        initStringInfo(&cols);
        for(int j=0;j<RelationGetDescr(heap)->natts;j++){
            Form_pg_attribute a=TupleDescAttr(RelationGetDescr(heap),j);
            AttrNumber col;
            if(a->attisdropped) continue;
            col=get_attnum(RelationGetRelid(stage),NameStr(a->attname));
            if(col<=0 || a->attgenerated || get_atttype(RelationGetRelid(stage),col)!=a->atttypid)
                GUARD_ERROR("insert requires matching typed rows");
            appendStringInfo(&cols,"%s%s",cols.len?",":"",quote_identifier(NameStr(a->attname)));
        }
        query=psprintf("INSERT INTO %s (%s) OVERRIDING SYSTEM VALUE SELECT %s FROM ONLY %s",
             table,cols.data,cols.data,quote_qualified_identifier(
                 get_namespace_name(RelationGetNamespace(stage)),RelationGetRelationName(stage)));
        table_close(stage,NoLock);
        nulls[0]=nulls[1]='n';
    }else{
        const char *key=vertex?"vid":"eid";
        if(PG_ARGISNULL(2)) GUARD_ERROR("missing mutation keys");
        types[0]=INT8ARRAYOID;vals[0]=PG_GETARG_DATUM(2);
        if(w.mode==2){
            char *col;
            AttrNumber att;
            Form_pg_attribute a;
            if(PG_ARGISNULL(3)) GUARD_ERROR("missing property name");
            col=text_to_cstring(PG_GETARG_TEXT_PP(3));
            w.updated=att=get_attnum(w.target,col);
            if(att<=0 || !strcmp(col,key) || (vertex?!strcmp(col,"label_id"):
               (!strcmp(col,"src") || !strcmp(col,"dst") || !strcmp(col,"type_id"))))
                GUARD_ERROR("unknown property or immutable graph key");
            a=TupleDescAttr(RelationGetDescr(heap),att-1);
            if(a->attgenerated || a->attidentity) GUARD_ERROR("generated column");
            if(PG_ARGISNULL(4)) nulls[1]='n';
            else vals[1]=PG_GETARG_DATUM(4);
            if(binding && binding->assignments){
                ArrayType *values=binding->assignments;
                if(ARR_ELEMTYPE(values)!=TEXTOID || ARR_NDIM(values)!=1 ||
                   ARR_DIMS(values)[0]!=nkeys) GUARD_ERROR("invalid property vector");
                types[1]=TEXTARRAYOID;
                vals[1]=PointerGetDatum(values);nulls[1]=' ';
                query=psprintf("UPDATE ONLY %s AS t SET %s=x.v::%s FROM ROWS FROM "
                               "(pg_catalog.unnest($1),pg_catalog.unnest($2)) AS x(k,v) "
                               "WHERE t.%s=x.k",table,quote_identifier(col),
                               format_type_be(a->atttypid),key);
            }else if(k_interval(ids,nkeys)){
                const int64 *bounds=(const int64 *)ARR_DATA_PTR(ids);
                /* Never serialize the entire array into the planner twice. */
                types[0]=INT8OID;vals[0]=Int64GetDatum(bounds[0]);
                query=psprintf("UPDATE ONLY %s SET %s=$2::%s WHERE %s BETWEEN $1 AND " INT64_FORMAT,
                               table,quote_identifier(col),format_type_be(a->atttypid),key,bounds[nkeys-1]);
            }else
                query=psprintf("UPDATE ONLY %s SET %s=$2::%s WHERE %s=ANY($1)",
                               table,quote_identifier(col),format_type_be(a->atttypid),key);
        }else{
            nulls[1]='n';
            query=psprintf("DELETE FROM ONLY %s WHERE %s=ANY($1) RETURNING %s",table,key,
                            vertex?"vid":"src,dst,eid,type_id");
        }
    }
    table_close(heap,NoLock);
    PG_TRY();
    {
        int rc;
        if(profile){INSTR_TIME_SET_CURRENT(start);wal=pgWalUsage.wal_bytes;}
        k_active=&w;
        rc=SPI_execute_with_args(query,2,types,vals,nulls,false,0);
        k_active=NULL;
        if(rc!=(w.mode==1?SPI_OK_INSERT:w.mode==2?SPI_OK_UPDATE:SPI_OK_DELETE_RETURNING))
            GUARD_ERROR("unexpected mutation command");
    }
    PG_FINALLY();
    {
        k_active=NULL;
    }
    PG_END_TRY();
    changed=SPI_processed;
    if(profile){
        instr_time now;
        INSTR_TIME_SET_CURRENT(now);
        INSTR_TIME_SUBTRACT(now,start);
        profile->heap_us+=INSTR_TIME_GET_MICROSEC(now);
        profile->heap_wal+=pgWalUsage.wal_bytes-wal;
        INSTR_TIME_SET_CURRENT(start);wal=pgWalUsage.wal_bytes;
    }
    if(w.mode==1 && w.roots!=changed) GUARD_ERROR("missing insertion callbacks");
    if(w.mode==3) for(int64 j=0;j<changed;j++){
        if(vertex){
            KOwner *o=k_owner(&w,DatumGetInt64(k_row(j,1)));
            o->vertex=o->deleted=true;
        }else k_change(&w,DatumGetInt64(k_row(j,1)),DatumGetInt64(k_row(j,2)),
                       DatumGetInt64(k_row(j,3)),DatumGetInt32(k_row(j,4)),NULL,PROP_ESCAPE);
    }
    owners=w.bulk?w.roots:hash_get_num_entries(w.owners);
    if(shared && owners) k_endpoints(&w,owners);
    CommandCounterIncrement();
    PushActiveSnapshot(GetTransactionSnapshot());
    k_finish(&w);
    if(profile){
        instr_time now;
        INSTR_TIME_SET_CURRENT(now);
        INSTR_TIME_SUBTRACT(now,start);
        profile->publish_us+=INSTR_TIME_GET_MICROSEC(now);
        profile->publish_wal+=pgWalUsage.wal_bytes-wal;
        profile->changed_arcs+=w.arcs;
    }
    PopActiveSnapshot();
    SPI_finish();
    if(binding) return Int64GetDatum(changed);
    summary=psprintf("{\"changed\":" INT64_FORMAT ",\"owners\":" INT64_FORMAT
                     ",\"hot\":" INT64_FORMAT ",\"scanned_arcs\":" INT64_FORMAT "}",
                     changed,owners,w.mode==2?changed-w.roots:0,w.arcs);
    PG_RETURN_DATUM(DirectFunctionCall1(jsonb_in,CStringGetDatum(summary)));
}

Datum
pgadj_mutate(PG_FUNCTION_ARGS)
{
    return k_mutate(fcinfo,NULL,NULL);
}

/* The Cypher executor shares DML capture and publication with the SQL API.
 * Composite rows stay typed and never enter a staging table. */
int64
pgadj_dml(GDml *binding,Datum graph,const char *op,ArrayType *ids,const char *column,text *value,ArrayType *rows)
{
    LOCAL_FCINFO(call,6);
    InitFunctionCallInfoData(*call,NULL,6,InvalidOid,NULL,NULL);
    call->args[0]=(NullableDatum){graph,false};
    call->args[1]=(NullableDatum){CStringGetTextDatum(op),false};
    call->args[2]=(NullableDatum){PointerGetDatum(ids),ids==NULL};
    call->args[3]=(NullableDatum){column?CStringGetTextDatum(column):0,column==NULL};
    call->args[4]=(NullableDatum){PointerGetDatum(value),value==NULL};
    call->args[5]=(NullableDatum){0,true};
    return DatumGetInt64(k_mutate(call,rows,binding));
}
