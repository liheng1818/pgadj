#pragma once
// Fixed Dense records retain the exact 128-word ABI. Keep input arrays
// immutable even if the executor shares their Datums among expressions.
static ArrayType *imageArray(const DenseBlock &block)
{
    Datum values[128];
    for (int i=0;i<128;i++) values[i]=Int64GetDatum(block.w[i]);
    return construct_array(values,128,INT8OID,8,true,'d');
}

static void readImage(ArrayType *a,DenseBlock &block)
{
    if (ARR_NDIM(a)!=1 || ARR_LBOUND(a)[0]!=1 || ARR_DIMS(a)[0]!=128 ||
        ARR_HASNULL(a) || ARR_ELEMTYPE(a)!=INT8OID ||
        VARSIZE(a)!=ARR_OVERHEAD_NONULLS(1)+sizeof(block.w))
        elog(ERROR,"pgadj: invalid Dense image");
    memcpy(block.w,ARR_DATA_PTR(a),sizeof(block.w));
}

static void editShard(DenseBlock &block,int64 packed,int64 id,bool removing)
{
    int64 *w=block.w;
    if (w[0]!=SHARD || kind(packed)!=w[2] || !packed || !id || w[3]<0 || w[3]>PAIRS)
        elog(ERROR,"pgadj: unexpected Dense shard");
    int counter=peerRef(packed)==w[1] ? 7 : id>0 ? 5 : 6;
    int size=block.size();
    if (removing) {
        int i=0;
        while (i<size && (block.a(i)!=packed || block.b(i)!=id)) ++i;
        if (i==size || w[counter]<=0) elog(ERROR,"pgadj: missing Dense adjacency");
        --size;
        w[DHEAD+2*i]=block.a(size);
        w[DHEAD+2*i+1]=block.b(size);
        w[DHEAD+2*size]=w[DHEAD+2*size+1]=0;
        --w[counter];
    } else {
        if (size>=PAIRS || w[counter]<0 || w[counter]>=PAIRS)
            elog(ERROR,"pgadj: Dense shard capacity exceeded (60)");
        w[DHEAD+2*size]=packed;
        w[DHEAD+2*size+1]=id;
        ++size;
        ++w[counter];
    }
    w[3]=size;
}
