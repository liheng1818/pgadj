from workload import *
import json,psycopg2,os
from pathlib import Path
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def run(sql,params=None):
    c.execute(sql,params)
    return c.fetchall() if c.description else []
assert run("show data_directory")==[(os.environ['PGDATA'],)]
run("create extension pgadj; load 'pgadj';set statement_timeout='10s';set pgadj.enable_vm=on")
run("""create table assets(vid bigint primary key,label_id int not null,code bigint not null,
       t text,zone text,stamp bigint,unique(code,label_id));
       create table flows(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,val bigint)""")
run("""insert into assets select i,13,i,'asset'||i,'WH',i*10 from generate_series(1,10002)i; insert into flows select i,1,2+(i-1)%10000,37,100+i from generate_series(1,20000)i;insert into flows select 20000+i,i,10002,23,100 from generate_series(2,10001)i;set pgadj.dense_layout=direct""")
run('create index asset_time on assets(stamp desc) where label_id=13; create index route_cost on flows(val) where type_id=23')
run('vacuum(freeze,analyze) assets')
run('vacuum(freeze,analyze) flows')
run("""select pgadj.create_graph_index('supply','assets','flows','C32',23,'val','stamp',array['code','t','zone']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
values ('supply','Asset','{13}','code','{code,title,tick}','{code,t,stamp}','','','{}');
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name,logical_type)
values ('supply','ROUTES',23,'Asset','Asset','cost','val',''),('supply','USES',37,'Asset','Asset','cost','val','')""")
