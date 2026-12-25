\set ON_ERROR_STOP on
CREATE EXTENSION pgadj;
LOAD 'pgadj';
CREATE TABLE objects(vid bigint PRIMARY KEY,label_id int NOT NULL,oid bigint UNIQUE,kind bigint,ver bigint,ts bigint,data64 text,kid bigint UNIQUE,sid bigint UNIQUE,lastid bigint);
CREATE TABLE links(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,type_id int NOT NULL,ts bigint,pgadj_props jsonb);
CREATE TEMP TABLE vn(oid bigint,kind bigint,ver bigint,ts bigint,data64 text);
CREATE TEMP TABLE en(a bigint,k bigint,b bigint,vis bigint,ver bigint,ts bigint,d text);
\copy vn from 'work/nodes.tsv'
\copy en from 'work/edges.tsv'
INSERT INTO objects(vid,label_id,oid,kind,ver,ts,data64) SELECT oid,1,* FROM vn ORDER BY oid;
INSERT INTO objects(vid,label_id,kid) SELECT :nodes+row_number() OVER(ORDER BY oid),2,oid FROM (SELECT oid FROM vn UNION SELECT b FROM en) z;
INSERT INTO objects(vid,label_id,sid,lastid) SELECT max(vid)+1,3,1,:nodes FROM objects;
INSERT INTO links SELECT row_number() OVER(),s.vid,t.vid,e.k-123456788,e.ts,jsonb_build_object('vis',e.vis,'ver',e.ver,'data64',e.d) FROM en e JOIN objects s ON s.kid=e.a JOIN objects t ON t.kid=e.b;
ANALYZE objects;
ANALYZE links;
SELECT least(max(vid)+greatest(1000000,:nodes),65536+4*count(*)) AS capacity FROM objects \gset
SELECT pgadj._build('lb','objects'::regclass,'links'::regclass,NULL,'C32',1,'ts',NULL,'{}',:capacity);
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_) VALUES
 ('lb','LBObject','{1}','oid','{oid,kind,ver,ts,data64}','{oid,kind,ver,ts,data64}'),
 ('lb','LBKey','{2}','kid','{kid}','{kid}'),
 ('lb','LBCounter','{3}','sid','{sid,lastId}','{sid,lastid}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name) VALUES
 ('lb','LB0',1,'LBKey','LBKey','ts','ts'),('lb','LB1',2,'LBKey','LBKey','ts','ts');
SELECT * from pgadj.cypher('lb','MATCH (s:LBCounter {sid:1}) RETURN s.lastId') as t(x bigint);
