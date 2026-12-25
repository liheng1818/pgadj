"""A real non-HOT move, three snapshots and forced reuse after rollback."""
from driver import *
import hashlib
assert __debug__
run("set statement_timeout='40s'")
def client():
    a=psycopg2.connect('')
    a.autocommit=True
    cur=a.cursor()
    cur.execute("load 'pgadj';set pgadj.enable_vm=on")
    cur.execute("begin isolation level repeatable read")
    return a,cur
a,first=client()
b,mid=client()
stmt="""select * from pgadj.cypher_native('supply',
'MATCH (s:Asset {code:2}) RETURN s.title,s.tick',
'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(t text,n bigint)"""
def read(cur,title,tick,expected=None):
    cur.execute(stmt)
    assert cur.fetchall()==[(title,tick)]
    cur.execute("select ctid::text,t,stamp from assets where vid=2")
    tid,actual,n=cur.fetchone()
    assert (title,tick)==(actual,n)
    cur.execute("select pgadj.vertex_tid('supply',2)::text")
    assert cur.fetchone()[0]==tid
    cur.execute("select pgadj.node('supply',2)->>'visible_tid'")
    assert cur.fetchone()[0]==tid
    if expected is not None:assert tid==expected
    return tid
def mutate(col,v):
    return run("select pgadj.mutate('supply','vset','{2}',%s,%s)",(col,v))[0][0]
def dirty():return run("select pgadj.node('supply',2)->'cover_invalid'")[0][0]
def vacuum():
    run("vacuum (index_cleanup on,disable_page_skipping true) assets")
def plans():
    p=run("explain(analyze,format json) "+stmt)[0][0][0]['Plan']
    return (p['Vertex inline'],p['Vertex heap'])
x=read(first,'asset2',20)
assert not dirty() and plans()==(3,0),plans()
large=hashlib.shake_256(b'cross page').hexdigest(850)
assert mutate('t',large)['owners']==1
y=read(mid,large,20)
assert x.split(',')[0]!=y.split(',')[0],(x,y)
# The seed code and stamp are still inline. A later stamp change leaves only code.
assert dirty() and plans()==(2,1),plans()
run('begin')
mutate('t','新名字')
mutate('stamp','52')
read(c,'新名字',52)
read(first,'asset2',20,x)
read(mid,large,20,y)
run('commit')
z=read(c,'新名字',52)
assert run("select count(*) from pgadj.slot_history")==[(0,)]
print('PASS L1 cross-page visible TIDs',x,y,z)
vacuum()
read(first,'asset2',20,x)
read(mid,large,20,y)
assert dirty() and plans()==(1,1),plans()
print('PASS L2 old snapshots block unsafe refresh')
for conn in (a,b):conn.cursor().execute('commit');conn.close()
vacuum()
read(c,'新名字',52,z)
assert not dirty() and plans()==(3,0),(dirty(),plans())
print('PASS L3 VACUUM restored inline coverage and direct TID')
run("begin")
mutate('t','aborted')
read(c,'aborted',52)
run('rollback')
assert dirty()
read(c,'新名字',52,z)
vacuum()
assert not dirty() and plans()==(3,0)
read(c,'新名字',52,z)
print('PASS L4 abort candidate skipped and repaired')
run('begin')
for j in range(350):mutate('stamp',str(1000+j))
run('rollback')
assert dirty()
read(c,'新名字',52,z)
vacuum()
read(c,'新名字',52,z)
assert not dirty()
print('PASS L5 cross-page recovery of 350 aborted roots')
db.close()
