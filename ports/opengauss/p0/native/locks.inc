namespace native12 {
// Same key spaces as the live graph. The lock manager owns the locks. If
// try-locking a pair fails the caller must abort that attempt (no unlock).
static bool take(int64 key,bool physical,bool shared,bool attempt)
{
    if (!physical) {
        auto arg=Int64GetDatum(key);
        if (attempt)
            return DatumGetBool(DirectFunctionCall1(shared ? pg_try_advisory_xact_lock_shared_int8 :
                pg_try_advisory_xact_lock_int8,arg));
        DirectFunctionCall1(shared ? pg_advisory_xact_lock_shared_int8 : pg_advisory_xact_lock_int8,arg);
    } else {
        if ((key>>48)!=1 && (key>>48)!=3) elog(ERROR,"invalid lock target");
        auto hi=Int32GetDatum(int32(key>>24));
        auto lo=Int32GetDatum(int32(key & 16777215));
        if (attempt)
            return DatumGetBool(DirectFunctionCall2(shared ? pg_try_advisory_xact_lock_shared_int4 :
                pg_try_advisory_xact_lock_int4,hi,lo));
        DirectFunctionCall2(shared ? pg_advisory_xact_lock_shared_int4 : pg_advisory_xact_lock_int4,hi,lo);
    }
    return true;
}
}

extern "C" {
PG_FUNCTION_INFO_V1(p12_guard);
Datum p12_guard(PG_FUNCTION_ARGS)
{
    requireAdmin();
    int64 a=PG_GETARG_INT64(0),b=PG_GETARG_INT64(1);
    bool physical=PG_GETARG_BOOL(2),shared=PG_GETARG_BOOL(3),attempt=PG_GETARG_BOOL(4);
    if (b<a) { int64 tmp=b; b=a; a=tmp; }
    PG_RETURN_BOOL(take(a,physical,shared,attempt) && (a==b || take(b,physical,shared,attempt)));
}
}
