"""L3-C batch across multiple NODE pages and TID log boundaries."""
from driver import *
assert __debug__
old=psycopg2.connect('')
x=old.cursor()
x.execute('begin isolation level repeatable read')
q="""select count(*),count(*) filter(where ctid=pgadj.vertex_tid('supply',vid)),
sum(stamp),count(distinct t) from assets where vid between 53 and 1277"""
n=1225
x.execute(q)
initial=x.fetchone()
assert initial[:2]==(n,n)
def edit(col,val):
    res=run("select pgadj.mutate('supply','vset',array(select generate_series(1277,53,-1)::bigint),%s,%s)",(col,val))[0][0]
    assert res['changed']==res['owners']==n and not res['hot'] and not res['scanned_arcs'],res
    print(res)
edit('stamp','123')
current=(n,n,123*n,n)
assert run(q)==[current]
run('begin')
edit('t','跨页'*30)
assert run(q)==[(n,n,123*n,1)]
run('rollback')
assert run(q)==[current]
edit('stamp','-4210000')
x.execute(q)
assert x.fetchone()==initial
old.close()
assert run(q)==[(n,n,-4210000*n,n)]
run("vacuum(freeze,analyze) assets")
assert run(q)==[(n,n,-4210000*n,n)]
print('PASS crossed NODE and history pages, old snapshot, NULL-safe TID equality, rollback, VACUUM')
