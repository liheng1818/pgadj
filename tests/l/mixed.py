"""Interleave changed topology, TIDs, rolled-back inserts and recycled VIDs."""
from supply import *
assert __debug__
def mut(op,keys,col=None,val=None,src=None):
    return run("select pgadj.mutate('supply',%s,%s,%s,%s,%s)",(op,keys,col,val,src))[0][0]
def check(cur,i):
    cur.execute("""select * from pgadj.cypher_native('supply',
      'MATCH (s:Asset {code:$id}) RETURN s.title,s.tick',
      '{id}'::text[],array[%s]::bigint[],'{}'::text[],'{}'::text[]) as x(t text,s bigint)""",(i,))
    got=cur.fetchall()
    cur.execute("select t,stamp from assets where vid=%s",(i,))
    assert cur.fetchall()==got
    cur.execute("select pgadj.vertex_tid('supply',%s)::text",(i,))
    tid=cur.fetchone()[0]
    cur.execute("select ctid::text from assets where vid=%s",(i,))
    assert cur.fetchall()==([(tid,)] if got else [])
    cur.execute("select eid from pgadj.expand('supply',%s,'OUT') order by eid",(i,))
    edges=cur.fetchall()
    cur.execute('select eid from flows where src=%s order by eid',(i,))
    assert cur.fetchall()==edges
    return got,edges
run("select pgadj.reserve_vertices('supply',400)")
run("create temp table v(like assets);create temp table e(like flows)")
run("insert into v values (77,13,77,'new','zone',28,true,'data')")
run("insert into e select 900+i,77,i,23,i from generate_series(1,35)i")
run('begin')
mut('vinsert',None,src='v')
mut('einsert',None,src='e')
mut('vset',[77],'t','temporary')
assert check(c,77)[0]==[('temporary',28)]
run('rollback')
assert check(c,77)==([],[])
mut('vinsert',None,src='v')
mut('einsert',None,src='e')
mut('vset',[77],'t','committed')
assert check(c,77)[0]==[('committed',28)]
print('PASS L12 rolled back insertion, repeated VID and new XD route')
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute('begin isolation level repeatable read')
before=check(r,77)
run("select pgadj.detach_delete('supply','{77}')")
assert check(c,77)==([],[])
run("update v set t='reborn',stamp=300")
mut('vinsert',None,src='v')
mut('vset',[77],'t','again')
assert check(c,77)==([('again',300)],[])
for rel in ('assets','flows','pgadj.slot_history'):
    run('vacuum (index_cleanup on) '+rel)
assert check(r,77)==before
r.execute('commit')
assert check(r,77)==([('again',300)],[])
print('PASS L13 DETACH, VID reuse, old snapshot keeps value and outgoing edges')
run("begin")
mut('vset',[77],'stamp','88')
r.execute("set lock_timeout='2s'")
r.execute("vacuum (index_cleanup on) assets")
assert check(r,77)==([('again',300)],[])
run("commit")
r.execute('vacuum (index_cleanup on) assets')
assert check(r,77)==([('again',88)],[])
assert not run("select pgadj.node('supply',77)->'cover_invalid'")[0][0]
print('PASS L14 concurrent VACUUM skips active writer, next pass refreshes')
other.close();db.close()
