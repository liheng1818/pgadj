"""L3-B large publication, cycles, duplicate keys, parallel and shared endpoints."""
from driver import *
assert __debug__
run("set statement_timeout='80s';create temp table ie(like flows);insert into ie values(30100,1,1,23,5),(30101,10002,1,37,61)")
run("select pgadj.mutate('supply','einsert',null,null,null,'ie')")
old=psycopg2.connect('')
x=old.cursor()
q="select count(*) from pgadj.expand('supply',1,'OUT',37)"
x.execute('begin isolation level repeatable read')
x.execute(q)
assert x.fetchone()==(20000,)
def cut():
    a=run("select pgadj.detach_delete('supply','{1,1,10002}')")[0][0]
    print(a)
    assert a['vertices']['changed']==2 and a['edges']['changed']==30002
    assert run("select count(*) from flows")==[(0,)]
    assert run("select count(*) from assets a cross join lateral pgadj.expand('supply',a.vid)")==[(0,)]
    assert run("select count(*) from (select gen,vid from pgadj.slot_history group by gen,vid having count(*)>1) d")==[(0,)]
run('begin')
cut()
run('rollback')
assert run(q)==[(20000,)]
assert run("select count(*) from flows")==[(30002,)]
cut()
x.execute(q)
assert x.fetchone()==(20000,)
old.close()
run('vacuum (analyze) pgadj.slot_history')
assert run("select count(*) from assets")==[(10000,)]
print('PASS 30002 edges; crossing 2048-owner chunks, shared endpoints, loop, rollback and old reader')
