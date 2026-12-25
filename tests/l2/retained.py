"""Protect readers when old and new owners share the same VID and label."""
from driver import *
assert __debug__
def mask():
    node=run("select pgadj.node('supply',2)")[0][0]
    return node['cover_invalid'],node['retained_mask']
def mutate(col,v):
    return run("select pgadj.mutate('supply','vset','{2}',%s,%s)",(col,v))[0][0]
def check(cur,serial,title,tick,owner):
    cur.execute("""select * from pgadj.cypher_native('supply',
      'MATCH (s:Asset {code:$id}) RETURN s.code,s.title,s.tick',
      '{id}'::text[],array[%s]::bigint[],'{}'::text[],'{}'::text[]) as x(s bigint,t text,k bigint)""",(serial,))
    assert cur.fetchall()==[(serial,title,tick)]
    cur.execute("select ctid=pgadj.vertex_tid('supply',vid),code,t,stamp from assets where vid=2")
    assert cur.fetchone()==(True,serial,title,tick)
    cur.execute("select neighbor from pgadj.expand('supply',2,'OUT')")
    assert cur.fetchall()==[(owner,)]
def clean():
    run('vacuum (index_cleanup on,disable_page_skipping true) assets')
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute('load \'pgadj\';set pgadj.enable_vm=on')
run("select pgadj.add_vertex_property('supply','Asset','latitude','bigint')")
# An uncovered assignment may or may not remain on the same Heap page.
a=mutate('latitude','34')
if a['hot']:
    assert mask()==(False,0)
else:
    assert mask()==(True,15)
check(c,2,'asset2',20,10002)
clean()
print('PASS F6 typed column addition preserves unrelated certificates, HOT',a['hot'])
run("""create temp table v (like assets);insert into v values(2,13,500000,'reborn','South',-42,45);
       create temp table edges (like flows);
       insert into edges values (500001,2,7,23,1),(500002,3,2,37,1),(500003,4,2,37,1),(500004,5,2,37,1)""")
r.execute("begin isolation level repeatable read")
check(r,2,'asset2',20,10002)
run("begin")
run("select pgadj.detach_delete('supply','{2}')")
run("select pgadj.mutate('supply','vinsert',null,null,null,'v')")
run("select pgadj.mutate('supply','einsert',null,null,null,'edges')")
assert mask()==(True,0)
mutate('t','changed')
assert mask()==(True,0)
check(c,500000,'changed',-42,7)
check(r,2,'asset2',20,10002)
run('commit')
clean()
assert mask()==(True,0)
check(c,500000,'changed',-42,7)
check(r,2,'asset2',20,10002)
r.execute('commit')
clean()
assert mask()==(False,0)
check(r,500000,'changed',-42,7)
print('PASS F7 topology change, same VID and label with different key, name and scalar')
run('begin')
mutate('stamp','-33')
run('savepoint sv')
mutate('t','discard')
run('rollback to savepoint sv')
check(c,500000,'changed',-33,7)
assert mask()==(True,10)
run('commit')
clean()
check(r,500000,'changed',-33,7)
print('PASS F8 rollback to savepoint does not re-enable any certificate prematurely')
other.close();db.close()
