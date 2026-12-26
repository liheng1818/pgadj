-- Use a new PG18 test database with no extensions. The entire fixture rolls back.
\set ON_ERROR_STOP on
BEGIN ISOLATION LEVEL READ COMMITTED;
\ir fixture.sql
CREATE FUNCTION pg_temp.expect(ok boolean, scenario text) RETURNS void
LANGUAGE plpgsql AS $$
BEGIN
  IF ok IS NOT TRUE THEN RAISE EXCEPTION 'failed: %',scenario; END IF;
END $$;
\ir b.sql
\ir c.sql
\ir d.sql
\ir e.sql
\ir f.sql
\ir g.sql
\ir h_batch.sql
\ir h_fusion.sql
\ir h_mapping.sql
\ir i_shortest_filter.sql
\ir i_distance.sql
\ir i_filter.sql
\ir i_reverse.sql
\ir i_late.sql
\ir i_guard.sql
\ir i_write.sql
\ir j_vector.sql
\ir j_delete.sql
ROLLBACK;
