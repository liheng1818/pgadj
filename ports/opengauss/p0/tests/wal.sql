-- Optional. Use a separate freshly seeded 8,192-vertex P0 database.
-- Compare neighboring LSNs. IO, checkpoints and other writers affect the delta.
BEGIN;
SELECT current_setting('wal_level'),current_setting('full_page_writes');
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,90000+x.vid,false))
FROM pgadj_p0.x1 x JOIN pgadj_p0.vertex v ON v.vid=x.vid+2 WHERE x.vid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,100000+x.vid,true))
FROM pgadj_p0.x1 x JOIN pgadj_p0.vertex v ON v.vid=x.vid+3 WHERE x.vid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,110000+x.vid,true))
FROM pgadj_p0.x1 x JOIN pgadj_p0.vertex v ON v.vid=x.vid+4 WHERE x.vid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(pgadj_p0.replace_arc(x.xdref,v.x1ref,120000+x.vid,false))
FROM pgadj_p0.x1 x JOIN pgadj_p0.vertex v ON v.vid=x.vid+5 WHERE x.vid<=1000;
SELECT pg_current_xlog_insert_location();
SELECT count(*) AS verified FROM pgadj_p0.xd x WHERE x.id<=1000 AND writes=4
AND eid=120000+x.id AND w191=110000+x.id AND (peer>>32)=x.id+5;
ROLLBACK;
