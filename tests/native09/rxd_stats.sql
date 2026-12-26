-- Run in the observing session. No persistent extension upgrade required.
CREATE OR REPLACE FUNCTION pg_temp.rxd_stats()
RETURNS TABLE(rxd oid, generation bigint, width int,
  requests bigint, cached_claims bigint, direct_claims bigint, probe_misses bigint,
  refills bigint, bitmap_allocations bigint, extensions bigint, retired bigint,
  reused bigint, exhausted bigint, inspected bigint, stale bigint, horizon_rejects bigint)
AS '$libdir/pgadj','pgadj_rxd_stats' LANGUAGE C VOLATILE PARALLEL UNSAFE;
