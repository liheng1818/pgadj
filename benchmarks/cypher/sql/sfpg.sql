\set ON_ERROR_STOP on
\timing on
SET maintenance_work_mem='512MB';
SET work_mem='256MB';
CREATE EXTENSION pgadj;
LOAD 'pgadj';
BEGIN;
CREATE TABLE vertex(vid bigint not null, labels text, label_id int not null,id bigint not null,ts bigint,birthday bigint,length bigint,image text,ip text,browser text,lang text,content text,fn text,ln text,gender text,speaks text,email text,title text,name text,url text);
\copy vertex from 'work/sf/v.csv' with (format csv,delimiter '|',freeze true)
COMMIT;
CREATE UNIQUE INDEX vertex_vid ON vertex(vid);
CREATE UNIQUE INDEX vertex_business ON vertex(id,label_id);
CREATE INDEX vertex_label ON vertex(label_id);
CREATE INDEX person_fn ON vertex(fn) WHERE label_id=1;
ANALYZE vertex;
BEGIN;
CREATE TABLE e(src bigint not null,dst bigint not null,type_id int not null,ts bigint,eid bigint not null);
\copy e from 'work/sf/allpg.csv' with (format csv,delimiter '|',freeze true)
COMMIT;
CREATE UNIQUE INDEX e_id ON e(eid);
ANALYZE e;
SET pgadj.dense_layout='direct';
SET pgadj.enable_vm=on;
SELECT pgadj._build('sfadj','vertex'::regclass,'e'::regclass,null,'C32',1,'ts','ts',array['id','fn','ln'],:capacity);
\ir sfmodel.sql
\ir sfmodel2.sql
SELECT * FROM pgadj.cypher('sfadj','MATCH (p:Person {id:14}) RETURN p.firstName') AS t(v text);
