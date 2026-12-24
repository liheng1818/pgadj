"""After the mixed load, compare all touched neighborhoods to heap incidences."""
from cases import *
from load_core import connect
assert __debug__
db,c=connect()
c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set statement_timeout='120s'")
for rel in ('vertex','e','pgadj.slot_history'):
    c.execute('vacuum '+rel)
xs=build()
vs,es=fixture(xs)
nv=3181724+len(vs)+10200-sum(x['key'].startswith('VD') for x in xs)
ne=17256038+len(es)+80-sum(x['degree'] if x['key'].startswith('VD') else x['count'] if x['key'].startswith('ED') else 0 for x in xs)
c.execute("select (select count(*) from vertex),(select count(*) from e)")
assert c.fetchone()==(nv,ne)
print('PASS after VACUUM',nv,ne)
# Check the artificial subgraphs and the actual SF1 endpoints changed by EU1 and EU2.
seen=[x['vid'] for x in xs if 'degree' in x and not x['key'].startswith('VD')]
seen+=list(range(3210000,3210160))
c.execute('select src,dst from e where eid=any(%s)',([x['eid'] for x in xs if 'src' in x],))
seen=sorted(set(seen+[v for row in c.fetchall() for v in row]))
c.execute("create temp table targets(vid bigint primary key);insert into targets select unnest(%s::bigint[]);analyze targets",(seen,))
for d,col in [('OUT','src'),('IN','dst')]:
    c.execute('select t.vid,eid from targets t join e on t.vid=e.'+col+' order by 1,2')
    want=c.fetchall()
    c.execute("select t.vid,eid from targets t cross join lateral pgadj.expand('sfadj',t.vid,%s) order by 1,2",(d,))
    assert c.fetchall()==want
    print('PASS after recovery',d,len(seen),'owners',len(want),'incidences')
db.close()
