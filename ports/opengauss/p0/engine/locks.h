#pragma once
// These keys interoperate with all existing graph DML. The host owns the
// locks, isolation semantics, waits, rollback and deadlock detection.
static void checkGraphWriter()
{
    if (u_sess->utils_cxt.XactIsoLevel!=XACT_READ_COMMITTED)
        ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                       errmsg("cannot serialize graph mutation under a fixed snapshot, use READ COMMITTED")));
    PreventCommandIfReadOnly("pgadj graph mutation");
}

static void lockKey(int64 key,bool shared)
{
    DirectFunctionCall1(shared ? pg_advisory_xact_lock_shared_int8 : pg_advisory_xact_lock_int8,
                        Int64GetDatum(key));
}

static void lockParts(int32 first,int32 second,bool shared)
{
    DirectFunctionCall2(shared ? pg_advisory_xact_lock_shared_int4 : pg_advisory_xact_lock_int4,
                        Int32GetDatum(first),Int32GetDatum(second));
}

static void lockOwner(int64 ref,bool shared)
{
    if (kind(ref)!=X1 && kind(ref)!=Dense) elog(ERROR,"pgadj: invalid lock target");
    lockParts(int32(ref>>24),int32(ref&0xffffff),shared);
}
