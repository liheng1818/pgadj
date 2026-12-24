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
       t text,zone text,stamp bigint,flag boolean,detail text,unique(code,label_id));
       create table flows(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,val bigint)""")
for i,title,t in nodes:
    run("insert into assets values (%s,13,%s,%s,'WH',%s,%s,%s)",(i,i,title,t,None if i%3==0 else bool(i%2),None if i%5==0 else ('货架'+str(i))*300))
for no,(a,b,k,v) in enumerate(edges,1):
    run("insert into flows values(%s,%s,%s,%s,%s)",(no,a,b,k,v))
run('create index asset_time on assets(stamp desc) where label_id=13; create index route_cost on flows(val) where type_id=23')
run('vacuum(freeze,analyze) assets')
run('vacuum(freeze,analyze) flows')
run("""select pgadj.create_graph_index('supply','assets','flows','C32',23,'val','stamp',array['code','t','zone']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
values ('supply','Asset','{13}','code','{code,title,tick,active,descr}','{code,t,stamp,flag,detail}','','','{}');
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name,logical_type)
values ('supply','ROUTES',23,'Asset','Asset','cost','val',''),('supply','USES',37,'Asset','Asset','cost','val','')""")
