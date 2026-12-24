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


def native(q,cols="name text",value=None,g="demo"):
    third="" if value is None else ","+value
    return f"select * from pgadj.cypher_native('{g}'," + "$cy$"+q+"$cy$"+third+f") as n({cols})"
