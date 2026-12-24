from supply import *
import time
from concurrent.futures import ThreadPoolExecutor
assert __debug__
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set statement_timeout='12s';set pgadj.enable_vm=on")
q="""select * from pgadj.cypher_native('supply',
'MATCH (s:Asset {code:1})-[r:ROUTES]->(d:Asset) RETURN s.title,r.cost AS v,d.code AS k ORDER BY k,v',
'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(t text,n bigint,k bigint)"""
def view(cur):
    cur.execute(q)
    return cur.fetchall()
def reject(sql,code):
    try:run(sql)
    except psycopg2.Error as err:
        assert err.pgcode==code,(err.pgcode,err)
    else:raise AssertionError(sql)
def state(cur):
    cur.execute("select count(*) from pgadj.expand('supply',11,'IN',23) where neighbor=1")
    return cur.fetchone()[0]
reject("update assets set t='bad'",'55000')
reject("select pgadj.mutate('supply','eset','{1}','src','3')",'55000')
reject("select pgadj.mutate('supply','vdelete','{1}')",'23503')
run("create temp table stage(like flows);insert into stage values(987,1,400,23,12,'bad')")
reject("select pgadj.mutate('supply','einsert',null,null,null,'stage')",'55000')
assert not run("select * from flows where eid=987")
print('PASS K8 direct DML, illegal property, connected DELETE and dangling endpoint guards')
r.execute('begin isolation level repeatable read')
a=view(r)
assert state(r)==2
run("begin;select pgadj.mutate('supply','vset','{1}','t','published');select pgadj.mutate('supply','eset','{1}','val','200');select pgadj.mutate('supply','edelete','{19}')")
b=[('published',200,11),('published',111,12)]
assert view(c)==b and view(r)==a and state(c)==1
run('savepoint s')
run("select pgadj.detach_delete('supply','{1}')")
assert view(c)==[]
run('rollback to s')
assert view(c)==b
run('commit')
for tab in ['assets','flows','pgadj.slot_history']:run('vacuum (freeze,analyze) '+tab)
assert view(r)==a and state(r)==2
r.execute('commit')
assert view(r)==b and state(r)==1
print('PASS K8 MVCC old reader, VACUUM, savepoint, visibility and reverse adjacency')
run("begin;select pgadj.mutate('supply','vset','{1}','t','in progress')")
with ThreadPoolExecutor(1) as pool:
    future=pool.submit(r.execute,"select pgadj.mutate('supply','eset','{1}','val','300')")
    for _ in range(200):
        if run('select pg_backend_pid()=any(pg_blocking_pids(%s))',(other.get_backend_pid(),))[0][0]:break
        time.sleep(.01)
    else:raise AssertionError('no interlock')
    run('commit')
    future.result(timeout=6)
assert view(c)==[('in progress',300,11),('in progress',111,12)],view(c)
print('PASS K9 waiting writer sees preceding committed changes on the same owner')
other.close()
db.close()
