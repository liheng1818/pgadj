"""Reach the horizon, then reuse XD slots, directory slots, leaves and branches."""
from driver import *
assert __debug__
run("create temp table changes(like flows);insert into changes select 50000+i,3,i,23,i from generate_series(4,29)i")
run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")
def check(cur):
    cur.execute("select eid,visible_tid from pgadj.expand('supply',3,'OUT') union all select eid,visible_tid from pgadj.expand('supply',1,'OUT') where eid=1 order by eid")
    rows=cur.fetchall()
    cur.execute("select eid,ctid from flows where src=3 or eid=1 order by eid")
    assert cur.fetchall()==rows
    return rows
def change(i):
    assert run("select pgadj.mutate('supply','eset','{50004,1}','val',%s)",(str(i),))[0][0]['changed']==2
def size():
    return run("select pg_relation_size(dense),pg_relation_size(rxd) from pgadj.registry where name='supply'")[0]
def queue():
    return dict(run("select kind,count(*) from pgadj.retired_aux group by kind"))
other=psycopg2.connect('')
x=other.cursor()
x.execute("begin isolation level repeatable read")
initial=check(x)
for i in range(6):change(i)
sizes=size()
q=queue()
assert check(x)==initial and check(c)!=initial
assert all(q[k]>=6 for k in (3,4,6)),q
other.rollback();other.close()
run("select pg_current_xact_id()")
assert run("select bool_and(pgadj._past_horizon(retired)) from pgadj.retired_aux")==[(True,)]
print("PASS old XD and directory cells protected",sizes,q)
a=check(c)
run("begin")
change(102)
assert check(c)!=a
run("rollback")
assert check(c)==a
for i in range(128):
    change(i)
assert size()==sizes and queue()==q,(sizes,size(),q,queue())
check(c)
run("select pgadj.dense_info('supply',1,37)")
print("PASS rollback and 128 committed rewrites, stable physical sizes",size(),queue())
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
run("checkpoint")
change(400)
committed=check(c)
restart()
assert check(c)==committed
run("begin")
change(401)
run("checkpoint")
restart()
assert check(c)==committed
change(402)
assert check(c)!=committed
assert run("select val from flows where eid=1")==[(402,)]
print("PASS branch and slot WAL replay, abort, subsequent claim")
run("set statement_timeout='120s';create temp table adds(like flows);insert into adds select 1000000+i*1000+j,1,j,100+i,j from generate_series(1,86)i,generate_series(2,150)j")
assert run("select pgadj.mutate('supply','einsert',null,null,null,'adds')")[0][0]['changed']==86*149
def multi():
    assert run("select count(*) from pgadj.expand('supply',1,'OUT',101)")==[(149,)]
    assert run("select count(*) from pgadj.expand('supply',1,'OUT',186)")==[(149,)]
    assert run("select count(*) from pgadj.expand('supply',1,'OUT')")==[(20000+86*149,)]
multi()
for i in range(14):
    run("select pgadj.mutate('supply','eset','{1001002}','val',%s)",(str(i),))
    if i==5:plateau=size()
    if i>=6:assert size()==plateau,(size(),plateau)
    multi()
assert all(queue()[k]>0 for k in (7,8))
print("PASS multi-page directory root and child reuse with 87 groups",plateau,queue())
