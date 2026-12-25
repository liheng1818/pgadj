"""Cross-check every vertex projection mode under an old and a fresh snapshot."""
from driver import *
assert __debug__
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on;set statement_timeout='30s'")
r.execute('begin isolation level repeatable read')
def check(cur):
    def fetch(q,params=None):
        cur.execute(q,params)
        return cur.fetchall()
    baseline=fetch("select vid,t,zone,stamp from assets where vid between 2 and 10001 order by vid")
    for mode in ('direct','batch','auto'):
        q="select neighbor,value1,value2,vertex_value from pgadj.bfs_project('supply',1,1,'OUT',37,'stamp','t','zone',%s) order by neighbor"
        got=fetch(q,(mode,))
        assert got==baseline,(mode,got[:2],baseline[:2],len(got))
        q="select neighbor,value1,value2,vertex_value from pgadj.expand_project('supply','{1}','OUT','{37}',false,'stamp','t','zone',%s) order by neighbor"
        res=fetch(q,(mode,))
        assert res[::2]==res[1::2]==baseline
    expected=[(x[0],x[3]) for x in baseline]
    assert fetch("select neighbor,vertex_value from pgadj.bfs_vertex('supply',1,1,'OUT',37,'stamp',NULL) order by 1")==expected
    assert fetch("select neighbor,vertex_value from pgadj.expand_project('supply','{1}','OUT','{37}',false,'stamp') order by neighbor")[::2]==expected
    return baseline[:10]
old=check(r)
for col,val in [('stamp','42'),('t','王'*9),('zone','跨'*7)]:
    run("select pgadj.mutate('supply','vset',array(select generate_series(2,609)::bigint),%s,%s)",(col,val))
assert check(c)!=old and check(r)==old
print('PASS L9 direct, batch, auto, BFS scalar, old and new snapshots on 10000 vertices')
r.execute('commit')
run('vacuum (index_cleanup on) assets')
assert check(r)==check(c)
print('PASS L10 UTF-8 overflow bypass and VACUUM')
run("select pgadj.mutate('supply','vset','{2}','t',NULL)")
run("select pgadj.mutate('supply','vset','{2}','stamp',NULL)")
run("select pgadj.mutate('supply','vset','{2}','zone','')")
check(c)
run('vacuum (index_cleanup on) assets')
assert check(c)[0]==(2,None,'',None)
print('PASS L11 NULL versus empty string and expired scalar')
other.close();db.close()
