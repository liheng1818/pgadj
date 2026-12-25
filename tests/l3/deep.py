"""L3-A three levels, non-rightmost parent and leaf, upper bounds and scan order."""
from driver import *
assert __debug__
run("set statement_timeout='120s';create temp table ix(like flows);insert into ix select i,1,2+i%10000,37,i from generate_series(40001,200000) i")
run("select pgadj.mutate('supply','einsert',null,null,null,'ix')")
def group():
    return run("select pgadj.dense_info('supply',1,37)")[0][0]['groups'][0]
assert group()['height']==3
for eid in [1,125000,199999]:
    a=run("select pgadj.mutate('supply','edelete',array[%s]::bigint[])",(eid,))[0][0]
    assert a['scanned_arcs']<550,a
    g=group()
    assert g['first']==0 and g['height']==3
    print('deleted',eid,a,g)
assert run("select count(*) from pgadj.expand('supply',1,'OUT',37)")==[(179997,)]
for target in (2,5002,10001,10002):
    assert run("select eid from pgadj.expand_into('supply',1,%s,'OUT',37) order by eid",(target,))==run("select eid from flows where src=1 and dst=%s order by eid",(target,))
print('PASS three levels, first/middle/tail deletes, cross-parent seeks and scan')
