"""Publish different names for SF1 Person vertices while a reader stays on the original snapshot."""
from run import *
import shutil,runpy
from load_core import connect as new_connection
assert __debug__ and db.autocommit
new,w=new_connection()
w.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set statement_timeout='90s'")
w.execute("checkpoint")
free=shutil.disk_usage('.').free//1048576
assert free>19,free
n=int(os.environ.get("L_PERSON_COUNT",9892))
assert 0<n<=9892
c.execute("begin isolation level repeatable read")
c.execute("select count(*),count(*) filter(where fn='Lchanged') from vertex where vid between 1 and %s and label_id=1",(n,))
assert c.fetchone()==(n,0)
w.execute("""select pgadj.mutate('sfadj','vset',
            array(select generate_series(1,%s)::bigint),'fn','Lchanged')""",(n,))
stats=w.fetchone()[0]
assert stats==dict(changed=n,hot=0,owners=n,scanned_arcs=0)
print('PASS SF1 committed while older snapshot active',stats,flush=True)
w.execute('select count(*) from pgadj.slot_history')
assert w.fetchone()==(0,)
w.execute("select count(*) from vertex where vid between 1 and %s and fn='Lchanged' and ctid=pgadj.vertex_tid('sfadj',vid)",(n,))
assert w.fetchone()==(n,)
c.execute("select count(*) from vertex where vid between 1 and %s and fn<>'Lchanged' and ctid=pgadj.vertex_tid('sfadj',vid)",(n,))
assert c.fetchone()==(n,)
print('PASS two snapshots verified TID count per view',n,flush=True)
def probe(cur,changed):
    for i in (1,n//2+1,n):
        cur.execute("select id,fn from vertex where vid=%s",(i,))
        key,expected=cur.fetchone()
        assert (expected=='Lchanged')==changed
        cur.execute("""select * from pgadj.cypher_native('sfadj',
       'MATCH (p:Person {id:$id}) RETURN p.firstName',
        '{id}'::text[],array[%s]::bigint[],'{}'::text[],'{}'::text[]) as z(t text)""",(key,))
        assert cur.fetchall()==[(expected,)]
probe(w,True)
probe(c,False)
sys.argv=['bench.py','aug']
runpy.run_path('bench.py',run_name='__main__')
from focus import focus
if n==9892:focus('old')
c.execute('commit')
probe(c,True)
if n==9892:focus('new')
w.execute('checkpoint')
w.execute('vacuum (index_cleanup on) vertex')
w.execute('checkpoint')
probe(w,True)
w.execute("select count(*) from generate_series(1,%s) i where (pgadj.node('sfadj',i)->>'cover_invalid')::boolean",(min(40,n),))
assert w.fetchone()==(0,)
w.execute("""select pg_relation_size(vi), pg_relation_size(node), pg_relation_size(rxd),pg_relation_size(dense)
             from pgadj.registry where name='sfadj'""")
Path("results/visibility.json").write_text(json.dumps(dict(stats=stats,after=w.fetchone())))
if n==9892:focus('vacuum')
print('PASS SF1 after commit and VACUUM, 40 probes',flush=True)
new.close()
db.close()
