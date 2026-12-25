"""Block-grouped publication and horizon-gated locator reuse."""
from driver import *
assert __debug__
run("set statement_timeout='90s'")
other=psycopg2.connect('')
x=other.cursor()
x.execute("begin isolation level repeatable read")
def check(cur,n):
    cur.execute("select count(*),sum(stamp),bool_and(ctid=pgadj.vertex_tid('supply',vid)) from assets where vid<=10000")
    got=cur.fetchone()
    assert got==(10000,n,True),got
def change(i):
    a=run("select pgadj.mutate('supply','vset',array(select generate_series(1,10000)::bigint),'stamp',%s)",(str(i),))[0][0]
    assert a['changed']==10000 and not a['scanned_arcs']
def size():
    return run("select pg_relation_size(vi) from pgadj.registry where name='supply'")[0][0]
def vacuum():
    run("vacuum(freeze,analyze) assets")
    run("vacuum(freeze,analyze,index_cleanup on) assets")
check(x,500050000)
change(1)
vacuum()
s=size()
change(2)
t=size()
assert s<t,(s,t)
check(x,500050000)
check(c,20000)
other.rollback();other.close()
vacuum()
for i in range(3,7):
    change(i)
    vacuum()
    assert size()==t,(t,size())
    check(c,10000*i)
print('PASS all 10000 locators, old snapshot, VACUUM and four cycles of reuse',s,t,size())
