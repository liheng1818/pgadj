-- Run before seeding the benchmark, in an empty P0 schema.
BEGIN;
CREATE TABLE pgadj_p0.assertions (
    description text, ok boolean NOT NULL CHECK(ok)
) WITH(storage_type=astore);
SELECT pgadj_p0.seed(257);
CREATE TABLE pgadj_p0.refs WITH(storage_type=astore) AS
    SELECT s.x1ref AS x, d.x1ref AS dest,
           pgadj_p0.word(s.x1ref,4) AS xd, pgadj_p0.word(s.x1ref,5) AS root_ref,
           pgadj_p0.word(pgadj_p0.word(s.x1ref,5),32) AS leaf
    FROM pgadj_p0.vertex s, pgadj_p0.vertex d WHERE s.vid=1 AND d.vid=63;
INSERT INTO pgadj_p0.assertions SELECT 'no adjacency indexes',count(*)=0 FROM pg_index
WHERE indrelid IN ('pgadj_p0.x1'::regclass,'pgadj_p0.xd'::regclass,'pgadj_p0.dense'::regclass);
INSERT INTO pgadj_p0.assertions SELECT 'X1 physical identity and last word',
    count(*)=257 AND bool_and(pgadj_p0.pos(v.x1ref)=x.ctid AND pgadj_p0.word(v.x1ref,0)=x.vid
        AND pgadj_p0.word(v.x1ref,15)=0)
    FROM pgadj_p0.vertex v JOIN pgadj_p0.x1 x ON x.vid=v.vid;
INSERT INTO pgadj_p0.assertions SELECT 'XD identity and last word',
    count(*)=257 AND bool_and(pgadj_p0.pos(x.xdref)=d.ctid AND pgadj_p0.word(x.xdref,191)=0)
    FROM pgadj_p0.x1 x JOIN pgadj_p0.xd d ON d.id=x.vid;
INSERT INTO pgadj_p0.assertions SELECT 'multi-page ring with wrap',
    bool_and(pgadj_p0.walk(x1ref,69)=(vid+68)%257+1 AND pgadj_p0.walk(x1ref,258,0)=vid%257+1)
    FROM pgadj_p0.vertex;
INSERT INTO pgadj_p0.assertions SELECT '32 dense routes',count(*)=32 AND
    bool_and(pgadj_p0.walk(x,4,g)=5 AND pgadj_p0.word(pgadj_p0.word(root_ref,g),127)=0)
    FROM pgadj_p0.refs, generate_series(1,32) g;

-- Force the write to happen BEFORE the outer reader by using its return value
-- as the hop count. It is 1 for the first update to each physical record.
INSERT INTO pgadj_p0.assertions SELECT 'old X1 statement snapshot',
    pgadj_p0.walk(x,pgadj_p0.replace_arc(x,dest,41)::integer)=2 FROM pgadj_p0.refs;
INSERT INTO pgadj_p0.assertions SELECT 'old XD statement snapshot',
    pgadj_p0.walk(x,pgadj_p0.replace_arc(xd,dest,42)::integer,0)=2 FROM pgadj_p0.refs;
INSERT INTO pgadj_p0.assertions SELECT 'old dense statement snapshot',
    pgadj_p0.walk(x,pgadj_p0.replace_arc(leaf,dest,43)::integer,32)=2 FROM pgadj_p0.refs;
INSERT INTO pgadj_p0.assertions SELECT 'new snapshot sees all three changes',
    pgadj_p0.walk(x,1)=63 AND pgadj_p0.walk(x,1,0)=63 AND pgadj_p0.walk(x,1,32)=63
    AND pgadj_p0.walk(x,1,31)=2 FROM pgadj_p0.refs;

-- Check the same physical addresses and exact counters after repeated changes.
SELECT pgadj_p0.replace_arc(x,dest,g) FROM pgadj_p0.refs, generate_series(1,20) g;
SELECT pgadj_p0.replace_arc(xd,dest,g) FROM pgadj_p0.refs, generate_series(1,20) g;
SELECT pgadj_p0.replace_arc(leaf,dest,g) FROM pgadj_p0.refs, generate_series(1,20) g;
INSERT INTO pgadj_p0.assertions SELECT 'unchanged X1/XD/leaf references, exact counts',
    pgadj_p0.word(x,3)=21 AND pgadj_p0.word(xd,1)=21 AND pgadj_p0.word(leaf,1)=21
    AND pgadj_p0.word(x,4)=xd AND pgadj_p0.word(root_ref,32)=leaf FROM pgadj_p0.refs;

INSERT INTO pgadj_p0.assertions SELECT 'XD separated EID write',
    pgadj_p0.replace_arc(xd,dest,2026,true)=22 FROM pgadj_p0.refs;
INSERT INTO pgadj_p0.assertions SELECT 'XD separated EID location',
    pgadj_p0.word(xd,191)=2026 AND pgadj_p0.word(xd,1)=22 FROM pgadj_p0.refs;

-- Simulate a structural XD move. No published function permits rebinding.
CREATE FUNCTION pgadj_p0.test_swap(x bigint,old_ref bigint) RETURNS integer AS $swap$
DECLARE
    nt tid;
    atid tid;
BEGIN
    INSERT INTO pgadj_p0.xd(id,peer) VALUES(1,x) RETURNING ctid INTO nt;
    UPDATE pgadj_p0.x1 SET xdref=pgadj_p0.ref(2,1,nt)
        WHERE ctid=pgadj_p0.pos(x) AND xdref=old_ref RETURNING ctid INTO atid;
    IF NOT FOUND OR atid<>pgadj_p0.pos(x) THEN RAISE EXCEPTION 'swap moved X1'; END IF;
    DELETE FROM pgadj_p0.xd WHERE ctid=pgadj_p0.pos(old_ref);
    IF NOT FOUND THEN RAISE EXCEPTION 'old XD not deleted'; END IF;
    RETURN 1;
END;
$swap$ LANGUAGE plpgsql VOLATILE;
INSERT INTO pgadj_p0.assertions SELECT 'old route and deleted XD both visible to caller',
    pgadj_p0.walk(x,pgadj_p0.test_swap(x,xd),0)=63 FROM pgadj_p0.refs;
INSERT INTO pgadj_p0.assertions SELECT 'new route sees replacement',
    pgadj_p0.walk(x,1,0)=1 AND pgadj_p0.word(x,4)<>xd FROM pgadj_p0.refs;
SELECT count(*) AS checks_passed FROM pgadj_p0.assertions;
ROLLBACK;
SELECT count(*) AS remaining_vertices FROM pgadj_p0.vertex;
