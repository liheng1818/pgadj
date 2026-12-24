"""Client driver for an isolated postgres instance. No imports on the server."""
import os
from pathlib import Path
import psycopg2

assert __debug__
db=psycopg2.connect("")
db.autocommit=True
c=db.cursor()


def rows(q,args=None):
    c.execute(q,args)
    return c.fetchall() if c.description else []


def val(q,args=None):
    return rows(q,args)[0][0]


assert Path(val("show data_directory"))==Path(os.environ["PGDATA"])
assert Path(os.environ["PGHOST"]).parent==Path.cwd()/"build"
rows("create extension pgadj;load 'pgadj';set jit=off;set statement_timeout='120s'")
assert not val("select exists(select from pg_language where lanname='plpython3u')")


def register(g,label,ids,props,key="id"):
    rows("insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_) "
         "values(%s,%s,%s,%s,%s,%s)",(g,label,ids,key,list(props),list(props.values())))


def demo():
    rows("""create table people(vid bigint primary key,label_id integer not null,id bigint,
              fn text,ln text,created bigint, active boolean, unique (id,label_id));
       create table links(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,since bigint);
       insert into people values(1,7,101,'Lei','Li',1,true),(2,7,105,'Lin','Chen',2,false),
           (3,8,101,'Company',NULL,3,true),(4,7,4398046511333,NULL,'Long',4,true),
           (5,7,0,'张三','赵',5,NULL);
       insert into links values(1,1,2,17,2025)""")
    rows("vacuum(freeze,analyze) people")
    rows("vacuum(freeze,analyze) links")
    val("""select pgadj.create_graph_index('demo','people','links','C32',17,'since','created',
             ARRAY['id','fn','ln'])""")
    register("demo","Person",[7],dict(id="id",firstName="fn",lastName="ln",active="active"))
    register("demo","Company",[8],dict(id="id",name="fn"))
    register("demo","Entity",[7,8],dict(id="id",name="fn"))


def native(q,cols="name text",value=None,g="demo"):
    third="" if value is None else ","+value
    return f"select * from pgadj.cypher_native('{g}'," + "$cy$"+q+"$cy$"+third+f") as n({cols})"
