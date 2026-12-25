"""Global horizon blocks reclamation across an RR reader and abort."""
from driver import *
assert __debug__
run("create temp table changes(like flows);insert into changes select 50000+i,3,i,23,i from generate_series(4,163)i")
run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")
def size():
    return run("select pg_relation_size(dense) from pgadj.registry where name='supply'")[0][0]
def queue():
    return run("select count(*) from pgadj.retired_leaf")[0][0]
def edit(i):
    r=run("select pgadj.mutate('supply','eset','{50004}','val',%s)",(str(i),))[0][0]
    assert r['changed']==1
def verify(c):
    c.execute("select eid,neighbor,visible_tid from pgadj.expand('supply',3,'OUT') order by eid")
    a=c.fetchall()
    c.execute("select eid,dst,ctid from flows where src=3 order by eid")
    assert a==c.fetchall()
    return a
old=psycopg2.connect('')
x=old.cursor()
x.execute("begin isolation level repeatable read")
start=verify(x)
s=size()
for i in range(4):edit(42+i)
assert size()==s+4*8192 and queue()==4,(s,size(),queue())
assert verify(x)==start and verify(c)!=start
old.rollback()
old.close()
print("PASS no premature reuse under RR",s,size(),queue())
t=size()
current=verify(c)
run("select pg_current_xact_id()")
assert run("select count(*) from pgadj.retired_leaf where pgadj._past_horizon(retired)")==[(4,)]
run("begin")
edit(99)
assert verify(c)!=current
print("within abort",size(),queue())
run("rollback")
assert verify(c)==current and queue()==4
print("after abort",size(),queue())
for i in range(32):
    edit(100+i)
    verify(c)
assert queue()==4 and size()==t,(queue(),size(),t)
print("PASS rollback and 32 replacements without Dense growth",size(),queue())


# Exercise WAL recovery only in the disposable, local-socket cluster.
import driver,subprocess
root=Path(os.environ['PGHOST']).resolve()
data=root/'data'
ctl=root/'usr/lib/postgresql/18/bin/pg_ctl'
assert root.parent==(Path.cwd()/'build').resolve() and root.name.startswith('a-')
assert str(data)==os.environ['PGDATA']==run("show data_directory")[0][0]
assert run("show listen_addresses")==[('',)]
for setting in ['fsync','synchronous_commit','full_page_writes']:
    assert run("show "+setting)==[('on',)]
def restart():
    global db,c
    subprocess.run([ctl,'-D',data,'-w','-m','immediate','stop'],check=True)
    db.close()
    subprocess.run([ctl,'-D',data,'-l',root/'log','-w','start'],check=True)
    db=psycopg2.connect('')
    db.autocommit=True
    c=db.cursor()
    driver.db,driver.c=db,c
    run("load 'pgadj';set pgadj.dense_layout=direct")
def committed():
    assert verify(c)==published and queue()==4 and size()==t
    assert run("select val from flows where eid=50004")==[(900,)]
run("checkpoint")
edit(900)
published=verify(c)
restart()
committed()
run("begin")
edit(901)
run("checkpoint")
restart()
committed()
edit(902)
assert queue()==4 and size()==t
verify(c)
print("PASS committed/aborted recycled leaf recovery, allocation after crash")
