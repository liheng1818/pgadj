/* Reuse adjacency for repeated expansion inputs, including non-aggregating
 * patterns. Cache only on the second visit. Replaying in input order keeps
 * row multiplicity, EID checks, optional nulls and property filters outside
 * the cache. Never evict an array still referenced by the recursive walker. */
#define GX_CACHE_SLOTS 2048
typedef struct GBatchEntry {
    int64 from;
    int kind,dir,att,n;
    GEdge *edges;
} GBatchEntry;

static GEdge *
gb_read(GQuery *q,int64 from,int kind,int dir,int att,int *n,bool *owned)
{
    GBatchEntry *entry;
    GEdge *edges;
    bool seen;
    *owned=true;
    if(!pgadj_trail_batch || q->work<64 || work_mem<512)
        return gx_expand(q->db,from,kind,dir,att,n);
    if(!q->cache){
        q->cache=MemoryContextAllocZero(q->batch,GX_CACHE_SLOTS*sizeof(GBatchEntry));
        q->space=(Size)work_mem*256-GX_CACHE_SLOTS*sizeof(GBatchEntry);
    }
    entry=q->cache+(hash_bytes_uint32((uint32)from^((uint32)kind<<18)^dir)&(GX_CACHE_SLOTS-1));
    seen=entry->from==from && entry->kind==kind && entry->dir==dir && entry->att==att;
    if(seen && entry->edges){
        q->info->cache_hits++;*owned=false;*n=entry->n;
        return entry->edges;
    }
    edges=gx_expand(q->db,from,kind,dir,att,n);
    if(!entry->edges && q->space){
        if(!seen) *entry=(GBatchEntry){.from=from,.kind=kind,.dir=dir,.att=att};
        else{
            Size size=Max(1,*n)*sizeof(GEdge);
            if(size+32<=q->space){
                entry->edges=MemoryContextAlloc(q->batch,size);
                entry->n=*n;
                if(*n) memcpy(entry->edges,edges,size);
                q->space-=size+32;
                q->info->cache_misses++;
            }
        }
    }
    return edges;
}
