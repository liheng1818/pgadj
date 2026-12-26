-- Optional. Use a separate freshly seeded 8,192-vertex P0 database.
-- Compare neighboring LSNs. IO, checkpoints and other writers affect the delta.
BEGIN;
SELECT current_setting('wal_level'),current_setting('full_page_writes');
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,90000+a.kid,false))
FROM pgadj_p0.person a JOIN pgadj_p0.x1 x ON x.ctid=pgadj_p0.pos(a.x1ref)
JOIN pgadj_p0.person v ON v.kid=a.kid+2 WHERE a.kid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,100000+a.kid,true))
FROM pgadj_p0.person a JOIN pgadj_p0.x1 x ON x.ctid=pgadj_p0.pos(a.x1ref)
JOIN pgadj_p0.person v ON v.kid=a.kid+3 WHERE a.kid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,110000+a.kid,true))
FROM pgadj_p0.person a JOIN pgadj_p0.x1 x ON x.ctid=pgadj_p0.pos(a.x1ref)
JOIN pgadj_p0.person v ON v.kid=a.kid+4 WHERE a.kid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,120000+a.kid,false))
FROM pgadj_p0.person a JOIN pgadj_p0.x1 x ON x.ctid=pgadj_p0.pos(a.x1ref)
JOIN pgadj_p0.person v ON v.kid=a.kid+5 WHERE a.kid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(*) AS verified FROM pgadj_p0.person a
JOIN pgadj_p0.x1 x ON x.ctid=pgadj_p0.pos(a.x1ref)
JOIN pgadj_p0.xd d ON d.ctid=pgadj_p0.pos(x.xdref)
JOIN pgadj_p0.person v ON v.kid=a.kid+5
WHERE a.kid<=1000 AND d.payload[2]=4 AND d.payload[4]=120000+a.kid
AND d.payload[192]=110000+a.kid AND d.payload[3]=v.x1ref;
ROLLBACK;
