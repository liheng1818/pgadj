"""Add a new physical property, including metadata & value rollback."""
from supply import *
import hashlib
assert __debug__
def meta():
    return run("select generation,file_ids,node_include,pg_relation_size(node) from pgadj.registry")
def add(col,kind):
    run("select pgadj.add_vertex_property('supply','Asset',%s,%s::regtype)",(col,kind))
def setval(k,v):
    return run("select pgadj.mutate('supply','vset','{1}',%s,%s)",(k,v))[0][0]
def query(cur):
    cur.execute("""select * from pgadj.cypher_native('supply',
      'MATCH (n:Asset {code:1}) RETURN n.title,n.city,n.zip,n.ok,n.since',
      '{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(t text,c text,z bigint,b boolean,n bigint)""")
    return cur.fetchall()
def reject(fn):
    try:fn()
    except psycopg2.Error as e:
        assert e.pgcode in {'22023','55000','42701'},e
    else:raise AssertionError('unmanaged schema change allowed')
start=meta()
run('begin')
add('city','text')
run('rollback')
assert not run("select 1 from pg_attribute where attrelid='assets'::regclass and attname='city'")
for col,kind in [('city','text'),('zip','integer'),('ok','boolean'),('since','bigint')]:add(col,kind)
assert meta()==start
reject(lambda:add('city','text'))
reject(lambda:add('title','text'))
reject(lambda:add('payload','bytea'))
reject(lambda:run('alter table assets add column unsafe text'))
empty=[('asset1',None,None,None,None)]
assert query(c)==empty
print('PASS L6 four typed properties, DDL rollback, guards, stable NODE/file identities')
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute("begin isolation level repeatable read")
assert query(r)==empty
large=hashlib.shake_256(b'city').hexdigest(6400)
run('begin')
for key,val in [('city',large),('zip','124'),('ok','true'),('since','1710000000000')]:
    assert setval(key,val)['changed']==1
assert query(r)==empty
expected=[('asset1',large,124,True,1710000000000)]
assert query(c)==expected
run('commit')
assert query(c)==expected and query(r)==empty
r.execute('commit')
assert query(r)==expected
print('PASS L7 old snapshot sees NULL, new sees 12800-byte property')
setval('city','上海')
run("vacuum (index_cleanup on) assets")
assert query(c)[0][1]=='上海'
setval('city',None)
assert query(c)[0][1] is None
run("select pgadj.compact('supply')")
assert query(c)==[('asset1',None,124,True,1710000000000)]
print('PASS L8 shrink, unset, compact and reload property metadata')
other.close();db.close()
