"""L3-D one sparse type and a one-page Dense group on a large hub."""
from driver import *
assert __debug__
def group():
    return run("select pgadj.dense_info('supply',1,37)")[0][0]['groups'][0]
def add(lo,hi):
    run("delete from ie;insert into ie select i+40000,1,i,23,i from generate_series(%s,%s)i",(lo,hi))
    run("select pgadj.mutate('supply','einsert',null,null,null,'ie')")
def patch(n):
    g=group()
    q="select neighbor,eid,visible_tid::text from pgadj.expand('supply',1,'OUT',23) order by eid"
    a=run("select pgadj.mutate('supply','eset','{40002}','val',%s)",(str(n+1000),))[0][0]
    assert a['scanned_arcs']<=n+5,a
    assert group()==g and g['physical']==20000
    assert run(q)==run("select dst,eid,ctid::text from flows where src=1 and type_id=23 order by eid")
    assert run("select count(*) from pgadj.expand('supply',1,'OUT',37)")==[(20000,)]
    print('PASS unchanged 20k tree, targeted group',n,a)
run('create temp table ie(like flows)')
add(2,2)
patch(1)
add(3,21)
patch(20)
add(22,161)
patch(160)
run("vacuum(freeze,analyze) flows")
patch(160)
