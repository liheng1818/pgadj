"""L3-A immutable search path, packed widening, leaf split and old snapshot."""
from driver import *
assert __debug__
old=psycopg2.connect('')
x=old.cursor()
x.execute('begin isolation level repeatable read')
def group(v):
    return run("select pgadj.dense_info('supply',%s)",(v,))[0][0]['groups'][0]
def same():
    for i,d,k,src,dst in [(1,'OUT',37,'src','dst'),(10002,'IN',23,'dst','src')]:
        assert run("select neighbor,eid,visible_tid::text from pgadj.expand('supply',%s,%s,%s) order by eid",(i,d,k))==run(f"select {dst},eid,ctid::text from flows where {src}=%s and type_id=%s order by eid",(i,k))
    for goal in (2,5001,10001,10002):
        assert run("select eid from pgadj.expand_into('supply',1,%s,'OUT',37) order by eid",(goal,))==run("select eid from flows where src=1 and dst=%s and type_id=37 order by eid",(goal,))
def edit(q):
    a=run(q)[0][0]
    assert 1<=a['scanned_arcs']<=510,a
    return a['scanned_arcs']
q="select count(*) from pgadj.expand('supply',1,'OUT',37)"
x.execute(q)
assert x.fetchone()==(20000,)
print('PASS initial height',group(1))
run("create temp table ie(like flows);insert into ie values(33001,1,5001,37,10)")
print('insert',edit("select pgadj.mutate('supply','einsert',null,null,null,'ie')"))
assert group(1)['first']==0
same()
print('update',edit("select pgadj.mutate('supply','eset','{25001}','val','321')"))
assert group(10002)['first']==0
run('begin')
print('delete',edit("select pgadj.mutate('supply','edelete','{20000}')"))
same()
run('rollback')
same()
x.execute(q)
assert x.fetchone()==(20000,)
x.execute("select val from flows where eid=25001")
assert x.fetchone()==(100,)
old.close()
print('PASS old snapshot, parallel keys, forward/reverse TIDs, rollback')
run("delete from ie;insert into ie values(16777217,5001,10002,23,9)")
edit("select pgadj.mutate('supply','einsert',null,null,null,'ie')")
same()
assert group(10002)['physical']==10001
print('PASS short-to-full leaf split',group(10002))
run("vacuum(freeze,analyze) flows")
same()
print('PASS vacuum after path copy')
