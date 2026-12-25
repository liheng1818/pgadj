-- Use a new PG18 test database with no extensions. The entire fixture rolls back.
\set ON_ERROR_STOP on
BEGIN ISOLATION LEVEL READ COMMITTED;
CREATE EXTENSION pgadj;
LOAD 'pgadj';
CREATE TABLE person(vid bigint PRIMARY KEY,label_id int NOT NULL,id bigint UNIQUE,name text,score float8,pgadj_props jsonb);
CREATE TABLE knows(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,
                   type_id int NOT NULL,since bigint,pgadj_props jsonb);
INSERT INTO person VALUES (1,1,101,'Alice'),(2,1,102,'Bob');
INSERT INTO knows VALUES (1,1,2,1,2020);
SELECT pgadj._build('demo','person'::regclass,'knows'::regclass,NULL,'C32',1,'since',NULL,'{}',100);
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
  VALUES ('demo','Person','{1}','id','{id,name,score}','{id,name,score}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
  VALUES ('demo','KNOWS',1,'Person','Person','since','since');
CREATE FUNCTION pg_temp.expect(ok boolean, scenario text) RETURNS void
LANGUAGE plpgsql AS $$
BEGIN
  IF ok IS NOT TRUE THEN RAISE EXCEPTION 'failed: %',scenario; END IF;
END $$;
\ir b.sql
\ir c.sql
\ir d.sql
\ir e.sql
ROLLBACK;
