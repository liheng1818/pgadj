"""Independent cover bits through an active writer, old snapshots and aborts."""
from driver import *
assert __debug__
sel="""select * from pgadj.cypher_native('supply',
'MATCH (s:Asset {code:$k}) RETURN s.code,s.title,s.tick',
'{k}'::text[],array[%s]::bigint[],'{}'::text[],'{}'::text[]) as x(id bigint,t text,n bigint)"""
def setv(col,x):
    v=run("select pgadj.mutate('supply','vset','{2}',%s,%s)",(col,x))[0][0]
    assert v['owners']==v['changed']==1 and not v['scanned_arcs']
def check(cur,mask,hits):
    cur.execute("select code,t,stamp,ctid=pgadj.vertex_tid('supply',2),pgadj.node('supply',2) from assets where vid=2")
    code,t,stamp,ok,node=cur.fetchone()
    assert ok and node['retained_mask']==mask,(node,mask)
    cur.execute(sel,(code,))
    assert cur.fetchall()==[(code,t,stamp)]
    cur.execute("explain(analyze, format json,timing off) "+sel,(code,))
    plan=cur.fetchone()[0][0]['Plan']
    got=(plan['Vertex inline'],plan['Vertex heap'])
    assert got==hits,(code,t,stamp,got,hits)
    return code,t,stamp
def clean():
    run("vacuum (index_cleanup on, disable_page_skipping true) assets")
def projection(cur):
    cur.execute("""select neighbor,value1,vertex_value from pgadj.expand_project(
    'supply','{1}','OUT','{37}',false,'code','zone',NULL,'auto') where neighbor=2""")
    actual=cur.fetchall()
    cur.execute("select vid,zone,code from assets where vid=2")
    assert actual==cur.fetchall()*2,actual
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute("begin isolation level repeatable read")
before=check(r,0,(4,0))
run("begin")
setv("t","京"*47)
assert check(r,11,(3,1))==before
assert check(c,11,(3,1))==(2,"京"*47,20)
projection(r);projection(c)
run("commit")
clean()
assert check(r,11,(3,1))==before
print('PASS F1 changed first string, ID, second text and scalar retained across snapshots')
setv("zone","new")
assert check(r,3,(3,1))==before
projection(r);projection(c)
run('begin')
setv('stamp','-5000')
assert check(c,2,(2,1))[-1]==-5000
run('rollback')
assert check(c,2,(2,1))[-1]==20
setv('code','400001')
assert check(r,0,(0,1))==before
assert check(c,0,(0,1))==(400001,"京"*47,20)
assert run("select count(*) from pgadj.slot_history")==[(0,)]
print('PASS F2 real ID change invalidates previous value, multiple writes and rollback')
r.execute('commit')
clean()
assert check(c,0,(3,1))==(400001,"京"*47,20)
setv('t','')
clean()
assert check(c,0,(4,0))==(400001,'',20)
setv('zone',None)
assert check(c,7,(4,0))==(400001,'',20)
projection(c)
run('set pgadj.enable_vm=off')
assert check(c,7,(0,1))==(400001,'',20)
run('set pgadj.enable_vm=on')
print('PASS F3 empty versus NULL, overflow, clean refresh and heap-only mode')
clean()
for n,bit in [(-4194304,1),(4194303,1),(-4194305,0),(4194304,0),(None,1),(2**63-1,0),(-2**63,0)]:
    setv('stamp',None if n is None else str(n))
    clean()
    setv('zone',str(n))
    assert check(c,6+bit,(4,0) if bit else (3,1))[-1]==n
    for query in ["select vertex_value from pgadj.bfs_vertex('supply',1,1,'OUT',37,'stamp',NULL) where neighbor=2",
                  "select distinct vertex_value from pgadj.expand_project('supply','{1}','OUT','{37}',false,'stamp') where neighbor=2"]:
        assert run(query)==[(n,)]
    clean()
print('PASS F4 signed packing limits, full-width bigint fallback, NULL, BFS and scalar projection')
other.close();db.close()
