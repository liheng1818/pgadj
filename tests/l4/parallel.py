"""Overlapping transactions: prove progress before commit, not just TPS."""
from driver import *
from concurrent.futures import ThreadPoolExecutor
import time
assert __debug__
b=psycopg2.connect('')
b.autocommit=True
y=b.cursor()
y.execute("load 'pgadj';set lock_timeout='2s';set statement_timeout='8s'")
for op,a,z in [('vset',3,4),('eset',20003,20004)]:
    run('begin')
    stmt="select pgadj.mutate('supply',%s,array[%s]::bigint[],%s,'7')"
    att='stamp' if op=='vset' else 'val'
    run(stmt,(op,a,att))
    if op=='eset':
        # Both terminate at 10002. A lock must conflict.
        y.execute("set lock_timeout='150ms'")
        try:y.execute(stmt,(op,z,att))
        except psycopg2.errors.LockNotAvailable:pass
        else:raise AssertionError("missing endpoint lock")
        y.execute("set lock_timeout='2s'")
    else:
        y.execute(stmt,(op,z,att))
        assert y.fetchone()[0]['changed']==1
    run("rollback")
assert run("select stamp from assets where vid in (3,4) order by vid")==[(30,),(7,)]
print('PASS disjoint vset progresses before rollback. Shared target blocks.')
run("begin")
run("select pgadj.mutate('supply','edelete','{1}')")
y.execute("select pgadj.mutate('supply','edelete','{20005}')")
assert y.fetchone()[0]['changed']==1
with ThreadPoolExecutor(1) as pool:
    future=pool.submit(y.execute,"select pgadj.mutate('supply','edelete','{10001}')")
    for i in range(100):
        if run("select cardinality(pg_blocking_pids(%s))",(b.get_backend_pid(),))[0][0]:break
        time.sleep(.01)
    else:raise AssertionError('second writer never blocked')
    run('commit')
    future.result(timeout=5)
    assert y.fetchone()[0]['changed']==1
for v,d,n in [(1,'OUT',19998),(2,'IN',0),(10002,'IN',9999)]:
    assert run("select count(*) from pgadj.expand('supply',%s,%s)",(v,d))==[(n,)]
print("PASS independent topology writers, then overlapping endpoints wait and reread")
for ids,expected in [(list(range(23,10023)),9980),([1,2,3,4,5,6,7,9,9,None],8)]:
    got=run("select pgadj.mutate('supply','vset',%s::bigint[],'stamp','42')",(ids,))[0][0]
    assert got['changed']==expected,got
assert run("select count(*) from assets where stamp=42 and ctid=pgadj.vertex_tid('supply',vid)")==[(9988,)]
print("PASS batch TIDs, gaps, duplicates, absent vertices, NULL")


stmt="""select result from pgadj.cypher_write('supply',
        'MATCH (a:Asset {code:$id}) SET a.tick=a.tick+1 RETURN a.tick',
        jsonb_build_object('id',%s))"""
run('begin')
assert run(stmt,(5,))==[([[43]],)]
y.execute(stmt,(6,))
assert y.fetchone()==([[43]],)
with ThreadPoolExecutor(1) as pool:
    future=pool.submit(y.execute,stmt,(5,))
    for i in range(100):
        if run("select cardinality(pg_blocking_pids(%s))",(b.get_backend_pid(),))[0][0]:break
        time.sleep(.01)
    else:raise AssertionError('Cypher write never blocked')
    run('commit')
    future.result(timeout=5)
    assert y.fetchone()==([[44]],)
print("PASS Cypher SET disjoint progress, contended increment rechecks committed value")


import json
new=run("""select properties_set,result from pgadj.cypher_write('supply',
    'UNWIND $codes AS k MATCH (a:Asset {code:k}) SET a.tick=$tick RETURN count(*)',
    %s::jsonb)""",(json.dumps({"codes":list(range(1,10001)),"tick":2026}),))
assert new==[(10000,[[10000]])],new
assert run("select count(*) from assets where stamp=2026 and ctid=pgadj.vertex_tid('supply',vid)")==[(10000,)]
print("PASS Cypher UNWIND 10,000 properties and heap TIDs")
