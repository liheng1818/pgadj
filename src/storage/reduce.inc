/* The join key is a validated (group,member) pair, never a lossy hash.
 * Only C32 graphs can use this kernel. SQL retains a general fallback. */
#include "common/hashfn.h"

static unsigned
pair_slot(uint64 *keys,unsigned mask,uint64 pair)
{
    unsigned slot=hash_bytes_uint32((uint32)pair ^ hash_bytes_uint32((uint32)(pair>>32)))&mask;
    while(keys[slot] && keys[slot]!=pair) slot=(slot+1)&mask;
    return slot;
}

PG_FUNCTION_INFO_V1(pgadj_group_posts);
Datum pgadj_group_posts(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Iter *a=palloc0(sizeof(Iter)),*b=palloc0(sizeof(Iter));
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    ArrayType *input=PG_GETARG_ARRAYTYPE_P(1);
    int n=array_length_1d(input,INT8OID);
    int64 *members=(int64 *)ARR_DATA_PTR(input);
    int64 cutoff=PG_GETARG_INT64(2),lo=PG_GETARG_INT64(3),hi=PG_GETARG_INT64(4);
    int mode=PG_GETARG_INT32(5);
    bool selected=PG_NARGS()==7;
    ArrayType *fids=selected ? PG_GETARG_ARRAYTYPE_P(6) : NULL;
    int64 *forums=selected ? (int64 *)ARR_DATA_PTR(fids) : NULL;
    Size budget=Min((Size)MaxAllocSize,(Size)work_mem*1024),span;
    unsigned mask=1023,used=0,groups=0,people=0;
    uint64 *keys;
    int64 *counts;
    uint32 *authors;
    unsigned char *seen;
    bool reverse;
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    if(r.meta.flags!=C32 || mode<0 || mode>2 || lo<=0 || hi<lo || hi>r.meta.marker)
        GUARD_ERROR("invalid C32 grouped traversal");
    span=(Size)(hi-lo+1)*sizeof(int64);
    if(span+(Size)n*sizeof(uint32)+r.meta.marker/8+1+(mask+1)*sizeof(uint64)>budget)
        goto too_large;
    budget-=span+(Size)n*sizeof(uint32)+r.meta.marker/8+1;
    seen=palloc0(r.meta.marker/8+1);
    keys=palloc0((mask+1)*sizeof(uint64));
    counts=palloc(span);
    memset(counts,0xff,span);
    authors=palloc(Max(n,1)*sizeof(uint32));
    if(selected){
        if(array_length_1d(fids,INT8OID)!=n) GUARD_ERROR("unaligned membership pairs");
    }else require_property(&r);
    for(int i=0;i<n;i++){
        int64 v=members[i];
        bool added=false;
        CHECK_FOR_INTERRUPTS();
        if(v<=0 || v>r.meta.marker || (!selected && (seen[v/8]&(1u<<(v%8))))) continue;
        if(!selected) reset_iter(&r,a,v,7,1);
        for(bool first=true;selected ? first : advance(a);first=false){
            int64 grp=selected ? forums[i] : a->item.neighbor;
            uint64 pair;
            unsigned slot;
            if(!selected && (a->prop_null || a->value<=cutoff)) continue;
            if(grp<lo || grp>hi) GUARD_ERROR("membership outside forum domain");
            pair=((uint64)grp<<32)|v;
            slot=pair_slot(keys,mask,pair);
            if(keys[slot]) continue;
            keys[slot]=pair;
            added=true;
            if(counts[grp-lo]<0){counts[grp-lo]=0;groups++;}
            if(++used*2>mask){
                unsigned old=mask;
                uint64 *prev=keys;
                if((Size)(mask+1)*3*sizeof(uint64)>budget) goto too_large;
                mask=mask*2+1;
                keys=palloc0((mask+1)*sizeof(uint64));
                for(unsigned j=0;j<=old;j++) if(prev[j])
                    keys[pair_slot(keys,mask,prev[j])]=prev[j];
                pfree(prev);
            }
        }
        if(added && !(seen[v/8]&(1u<<(v%8)))) authors[people++]=v;
        if(added || !selected) seen[v/8]|=1u<<(v%8);
    }
    r.prop=0;
    /* Probe from the smaller estimated incidence volume. Both variants
     * retain zero-count forums and count through every post edge. */
    reverse=mode==2 || (mode==0 && (uint64)people*30<groups);
    for(uint64 i=0;i<(reverse ? people : hi-lo+1);i++){
        uint64 seed;
        if(!reverse && counts[i]<0) continue;
        CHECK_FOR_INTERRUPTS();
        seed=reverse ? authors[i] : lo+i;
        reset_iter(&r,a,seed,reverse ? 2 : 5,reverse ? 1 : 0);
        while(advance(a)){
            reset_iter(&r,b,a->item.neighbor,reverse ? 5 : 2,reverse ? 1 : 0);
            while(advance(b)){
                uint64 grp=reverse ? b->item.neighbor : seed;
                uint64 user=reverse ? seed : b->item.neighbor;
                uint64 pair=(grp<<32)|user;
                if(keys[pair_slot(keys,mask,pair)]) counts[grp-lo]++;
            }
        }
    }
    for(int64 g=lo;g<=hi;g++) if(counts[g-lo]>=0){
        Datum row[]={Int64GetDatum(g),Int64GetDatum(counts[g-lo])};
        bool nulls[]={false,false};
        tuplestore_putvalues(rs->setResult,rs->setDesc,row,nulls);
        r.stats.rows++;
    }
    stream_free(&a->stream);stream_free(&b->stream);
    close_reader(&r,reverse?"member_posts":"forum_posts",rs->setResult);
    PG_RETURN_NULL();
too_large:
    ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("group state exceeds work_mem")));
    PG_RETURN_NULL();
}

/* A statement-local direct VID -> visible heap TID resolver. Return the
 * HOT member visible to this snapshot; no user-visible root shortcut. */
PG_FUNCTION_INFO_V1(pgadj_vertex_tid);
Datum pgadj_vertex_tid(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Route route={0};
    VertexRoot root;
    int64 vid=PG_GETARG_INT64(1);
    ItemPointerData *result=palloc(sizeof(*result));
    open_reader(&r,PG_GETARG_DATUM(0),true);
    r.vertices.text_root=&root;
    if(vid<=0 || !lookup_route(r.node,&r.meta,&r.vertices,vid,&route)){
        close_reader(&r,"vertex_tid",NULL);
        PG_RETURN_NULL();
    }
    *result=fetch_vertex_slot(&r.vertices,root.tid,vid,root.label)->tts_tid;
    close_reader(&r,"vertex_tid",NULL);
    PG_RETURN_POINTER(result);
}
