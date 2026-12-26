CREATE EXTENSION pgadj;
LOAD 'pgadj';
CREATE TABLE v(vid bigint PRIMARY KEY,label_id int NOT NULL,kid bigint UNIQUE,ts bigint);
CREATE TABLE e(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,type_id int NOT NULL,ts bigint);
INSERT INTO v SELECT i,1,i,i FROM generate_series(1,100000) i;
INSERT INTO e SELECT 25*(s-1)+j,s,1+((s-1+4*j)%40000),1,j
 FROM generate_series(1,40000) s CROSS JOIN generate_series(1,25) j ORDER BY 1;
ANALYZE v;
ANALYZE e;
SELECT pgadj._build('lb','v'::regclass,'e'::regclass,NULL,'C32',1,'ts',NULL,'{}',240000);
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_) VALUES('lb','V','{1}','kid','{kid,ts}','{kid,ts}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name) VALUES('lb','R',1,'V','V','ts','ts');
SELECT count(*) FROM v;
SELECT count(*) FROM e;
