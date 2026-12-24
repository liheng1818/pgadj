/* One frozen binding per batch, independent cursor state on both hops. */
PG_FUNCTION_INFO_V1(pgadj_expand_many);
Datum pgadj_expand_many(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Iter *it=palloc0(sizeof(Iter));
    ArrayType *a=PG_GETARG_ARRAYTYPE_P(1);
    int n=array_length_1d(a,INT8OID),k=reltype(fcinfo,2),d=direction(PG_GETARG_TEXT_PP(3));
    int64 *ids=(int64*)ARR_DATA_PTR(a);
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    bool exact=PG_GETARG_BOOL(4);
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),!exact);
    for(int i=0;i<n;i++){
        CHECK_FOR_INTERRUPTS();
        if(ids[i]<=0) GUARD_ERROR("invalid expansion seed");
        reset_iter(&r,it,ids[i],k,d);
        while(advance(it)){
            Datum row[]={Int64GetDatum(ids[i]),Int64GetDatum(it->item.neighbor),
                         Int64GetDatum(it->item.eid),PointerGetDatum(&it->visible)};
            bool nulls[]={false,false,false,!exact};
            tuplestore_putvalues(rs->setResult,rs->setDesc,row,nulls);
            r.stats.rows++;
        }
    }
    stream_free(&it->stream);
    close_reader(&r,"expand_many",rs->setResult);
    PG_RETURN_NULL();
}
static bool accept_stamp(int op,int64 cut,Iter *it)
{
    if(!op) return true;
    if(it->prop_null) return false;
    switch(op){
        case 1:return it->value<cut;
        case 2:return it->value<=cut;
        case 3:return it->value==cut;
        case 4:return it->value>=cut;
        case 5:return it->value>cut;
    }
    return false;
}
PG_FUNCTION_INFO_V1(pgadj_two_hop);
Datum pgadj_two_hop(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Iter *x=palloc0(sizeof(Iter)),*y=palloc0(sizeof(Iter));
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    unsigned char *allowed=NULL;
    int d,e,k,h,p,q,attr;
    int64 v;
    for(int i=0;i<12;i++) if(i!=6 && PG_ARGISNULL(i)) GUARD_ERROR("unexpected null traversal key");
    v=PG_GETARG_INT64(1);k=reltype(fcinfo,2);d=PG_GETARG_INT32(3);
    h=reltype(fcinfo,4);e=PG_GETARG_INT32(5);attr=PG_GETARG_INT32(7);
    p=PG_GETARG_INT32(8);q=PG_GETARG_INT32(10);
    if(v<=0 || d<0 || d>2 || e<0 || e>2 || p<0 || p>5 || q<0 || q>5 || attr<0)
        GUARD_ERROR("invalid two-hop input");
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    if(attr || p || q) require_property(&r);
    if(!PG_ARGISNULL(6)){
        ArrayType *a=PG_GETARG_ARRAYTYPE_P(6);
        int n=array_length_1d(a,INT8OID);
        int64 *ids=(int64 *)ARR_DATA_PTR(a);
        if(r.meta.marker/8+1>Min((Size)MaxAllocSize,(Size)work_mem*1024))
            GUARD_ERROR("target mask exceeds work_mem");
        allowed=palloc0(r.meta.marker/8+1);
        for(int i=0;i<n;i++){
            int64 t=ids[i];
            if(t>0 && t<=r.meta.marker) allowed[t/8]|=1u<<(t%8);
        }
    }
    reset_iter(&r,x,v,k,d);
    while(advance(x)){
        if(!accept_stamp(p,PG_GETARG_INT64(9),x)) continue;
        reset_iter(&r,y,x->item.neighbor,h,e);
        while(advance(y)){
            uint64 dest=y->item.neighbor;
            if(x->item.eid==y->item.eid ||
               (allowed && !(allowed[dest/8]&(1u<<(dest%8)))) ||
               !accept_stamp(q,PG_GETARG_INT64(11),y)) continue;
            {
                Datum row[]={Int64GetDatum(x->item.neighbor),Int64GetDatum(x->item.eid),
                     Int64GetDatum(dest),Int64GetDatum(y->item.eid),Int64GetDatum(y->value),
                     PointerGetDatum(&x->item.root),PointerGetDatum(&y->item.root),Int64GetDatum(x->value)};
                bool nulls[]={false,false,false,false,!r.prop||y->prop_null,false,false,!r.prop||x->prop_null};
                tuplestore_putvalues(rs->setResult,rs->setDesc,row,nulls);
                r.stats.rows++;
            }
        }
    }
    stream_free(&x->stream);stream_free(&y->stream);
    close_reader(&r,"two_hop",rs->setResult);
    PG_RETURN_NULL();
}

/* A breadth-first predecessor DAG. Finish the entire meeting layer. Each
 * predecessor entry represents an edge, so parallel shortest paths survive. */
typedef struct ParentArc { uint32 from,next; } ParentArc;
PG_FUNCTION_INFO_V1(pgadj_all_shortest);
Datum pgadj_all_shortest(PG_FUNCTION_ARGS)
{
    Reader r={0};
    Iter *it=palloc0(sizeof(Iter));
    ReturnSetInfo *rs=(ReturnSetInfo *)fcinfo->resultinfo;
    int64 start=PG_GETARG_INT64(1),end=PG_GETARG_INT64(2);
    int kind=reltype(fcinfo,3),dir=direction(PG_GETARG_TEXT_PP(4));
    int limit=PG_GETARG_INT32(5);
    Size avail=Min((Size)MaxAllocSize,(Size)work_mem*1024);
    uint32 *queue,*parents,head=0,tail=0,cap=64,used=0,maxarc;
    uint8 *dist;
    ParentArc *arc;
    Datum path[65];
    uint32 pos[65];
    if(limit<0||limit>64||start<=0||end<=0) GUARD_ERROR("invalid shortest path input");
    InitMaterializedSRF(fcinfo,MAT_SRF_USE_EXPECTED_DESC);
    open_reader(&r,PG_GETARG_DATUM(0),true);
    if((r.meta.marker+1)*9+cap*sizeof(ParentArc)>avail)
        ereport(ERROR,(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),errmsg("pgadj: path workspace exceeds work_mem")));
    if(start>r.meta.marker || end>r.meta.marker) goto done;
    {
        Route route={0};
        if(!lookup_route(r.node,&r.meta,&r.vertices,start,&route)) goto done;
    }
    maxarc=(avail-9*(r.meta.marker+1))/sizeof(ParentArc);
    queue=palloc((r.meta.marker+1)*sizeof(uint32));
    parents=palloc0((r.meta.marker+1)*sizeof(uint32));
    dist=palloc0(r.meta.marker+1);
    arc=palloc(cap*sizeof(ParentArc));
    dist[start]=1;queue[tail++]=start;
    while(head<tail){
        uint32 src=queue[head++];
        CHECK_FOR_INTERRUPTS();
        if(dist[src]>limit || (dist[end] && dist[src]>=dist[end])) break;
        reset_iter(&r,it,src,kind,dir);
        while(advance(it)){
            uint32 id=it->item.neighbor;
            if(!dist[id]){dist[id]=dist[src]+1;queue[tail++]=id;}
            if(dist[id]!=dist[src]+1) continue;
            if(++used==cap){
                if(cap>=maxarc) GUARD_ERROR("predecessor DAG exceeds work_mem");
                cap=Min(maxarc,cap*2);
                arc=repalloc(arc,cap*sizeof(ParentArc));
            }
            arc[used]=(ParentArc){src,parents[id]};
            parents[id]=used;
        }
    }
    if(dist[end]){
        int lastpos=dist[end]-1,j=lastpos;
        pos[j]=parents[end];path[j]=Int64GetDatum(end);
        while(j<=lastpos){
            CHECK_FOR_INTERRUPTS();
            if(j==0){
                Datum arr=PointerGetDatum(construct_array(path,lastpos+1,INT8OID,8,true,TYPALIGN_DOUBLE));
                bool missing=false;
                tuplestore_putvalues(rs->setResult,rs->setDesc,&arr,&missing);
                pfree(DatumGetPointer(arr));r.stats.rows++;j++;
            }else if(pos[j]){
                ParentArc a=arc[pos[j]];
                pos[j]=a.next;
                pos[--j]=parents[a.from];path[j]=Int64GetDatum(a.from);
            }else j++;
        }
    }
done:
    stream_free(&it->stream);
    close_reader(&r,"all_shortest",rs->setResult);
    PG_RETURN_NULL();
}
