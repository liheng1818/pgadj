CREATE EXTENSION pgadj;
CREATE FUNCTION pgadj.test_boundary(oid,bigint,bigint,int,boolean) RETURNS bigint
AS '$libdir/pgadj','pgadj_test_boundary' LANGUAGE C STRICT;
CREATE FUNCTION pgadj.test_notify(oid) RETURNS void
AS '$libdir/pgadj','pgadj_test_notify' LANGUAGE C STRICT;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA pgadj FROM PUBLIC;
CREATE TABLE vertex(vid bigint PRIMARY KEY,label_id int NOT NULL,prop text);
CREATE TABLE edge(eid bigint PRIMARY KEY,src bigint NOT NULL REFERENCES vertex,
 dst bigint NOT NULL REFERENCES vertex,type_id int NOT NULL);
INSERT INTO vertex VALUES(1,1,'x'),(2,1,'y');
INSERT INTO edge VALUES(1,1,2,1);
