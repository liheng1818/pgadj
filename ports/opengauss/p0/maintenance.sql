CREATE FUNCTION pgadj_p0.maintain_dense(person_key bigint) RETURNS integer
AS '$libdir/pgadj_p0','pgadj_maintain_dense' LANGUAGE C VOLATILE STRICT NOT FENCED;
