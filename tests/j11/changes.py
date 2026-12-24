"""Transactions around maintenance of frozen generations. Two real PG sessions."""
from supply import *
assert __debug__
other=psycopg2.connect('')
other.autocommit=True
reader=other.cursor()
reader.execute("load 'pgadj';set statement_timeout='4s';set lock_timeout='120ms'")
run("set lock_timeout='120ms'")
q="""select * from pgadj.cypher_native('supply',
'MATCH (a:Asset {code:1})-[r:ROUTES]->(b:Asset) RETURN a.title,r.cost,b.code AS k ORDER BY k,r.cost',
'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(t text,n bigint,k bigint)"""
def view(cursor=c):
    cursor.execute(q)
    return cursor.fetchall()
def signature():
    return run("""select generation,graph_id,vi,ei,node,rxd,dense,node_include,vertex_attr,cover,
        (select array_agg(model_id order by model_id) from pgadj.vertex_model),
        (select array_agg(model_id order by model_id) from pgadj.edge_model)
        from pgadj.registry where name='supply'""")[0]
def reject(sql,code=None,cursor=c):
    try:cursor.execute(sql)
    except psycopg2.Error as e:
        assert not cursor.connection.closed and e.pgcode and e.pgcode not in ('XX000','57014'),e
        if code:assert e.pgcode==code,(sql,e.pgcode,e)
        print('PASS rejected',e.pgcode,e.diag.message_primary[:110])
    else:raise AssertionError(sql)
old=signature()
before=[('asset1',101,11),('asset1',107,11),('asset1',111,12)]
assert view()==view(reader)==before
run("""create temp table incoming_v(like assets);
create temp table incoming_e(like flows);
insert into incoming_v select * from assets where vid=1;
update incoming_v set t='changed',stamp=500;
insert into incoming_v values(41,13,41,'added','WH',444,false,'new');
insert into incoming_e values(1,1,11,23,333),(100,1,41,23,444)""")
apply=f"select pgadj.apply_changes('supply',{old[0]},'incoming_v','incoming_e','{{}}','{{19}}')"
after=[('changed',333,11),('changed',111,12),('changed',444,41)]
reject(f"select pgadj.apply_changes('supply',{old[0]},'assets')",'22023')
reject(f"select pgadj.apply_changes('supply',{old[0]},null,null,'{{11}}')")
run("insert into incoming_v select * from incoming_v where vid=1")
reject(apply,'21000')
run("truncate incoming_v;insert into incoming_v select * from assets where vid=1;update incoming_v set t='changed',stamp=500;insert into incoming_v values(41,13,41,'added','WH',444,false,'new')")
assert signature()==old and view()==before
run('begin isolation level repeatable read')
reject(apply,'25000')
run('rollback')
reader.execute('begin')
assert view(reader)==before
reject(apply,'55P03')
reader.execute('rollback')
assert signature()==old
run('begin')
out=run(apply)[0][0]
assert (out['vertices_written'],out['edges_written'],out['edges_deleted'])==(2,2,1)
assert view()==after
reject(q,'55P03',reader)
reject(f"select pgadj.apply_changes('supply',{old[0]},null,null,'{{40}}')",'55P03',reader)
run('rollback')
assert signature()==old and view(reader)==view()==before
print('PASS reader/writer, writer/reader, writer/writer, rollback with both models')
run(apply)
now=signature()
assert now[0]>old[0] and now[1]==old[1] and all(x!=y for x,y in zip(now[2:7],old[2:7])) and now[7:]==old[7:]
assert view()==view(reader)==after
reject(apply,'40001')
reject("update assets set stamp=0 where vid=1")
assert signature()==now and view()==after
out=run(f"select pgadj.apply_changes('supply',{now[0]},null,null,'{{41}}','{{100}}')")[0][0]
assert (out['vertices_deleted'],out['edges_deleted'])==(1,1)
assert view()==view(reader)==after[:-1]
assert run("select count(*) from assets where vid=41")==[(0,)]
print('PASS upsert, delete, endpoint validation, generation check and fresh native traversal')
# A waiter must recheck the optimistic generation after the winner commits.
from concurrent.futures import ThreadPoolExecutor
import time
reader.execute("set lock_timeout='3s'")
reader.execute('prepare checkview as '+q)
reader.execute('execute checkview')
assert reader.fetchall()==after[:-1]
def conflict(expected):
    try:reader.execute(f"select pgadj.apply_changes('supply',{expected},null,null,'{{40}}')")
    except psycopg2.Error as err:return err.pgcode
    raise AssertionError('lost update')
def blocked():
    until=time.monotonic()+2
    while time.monotonic()<until:
        if run('select pg_backend_pid()=any(pg_blocking_pids(%s))',(other.get_backend_pid(),))[0][0]:return
        time.sleep(.01)
    raise AssertionError('expected blocked peer')
with ThreadPoolExecutor(max_workers=1) as pool:
    gen=signature()[0]
    run('begin')
    run("select pgadj.apply_changes('supply',%s,null,null,'{39}')",(gen,))
    future=pool.submit(conflict,gen)
    blocked()
    run('commit')
    assert future.result(timeout=4)=='40001'
    assert run('select vid from assets where vid>=39 order by vid')==[(40,)]
    reader.execute('execute checkview')
    assert reader.fetchall()==after[:-1]
    print('PASS queued writer rechecks version and rejects lost update')
    gen=signature()[0]
    run('begin')
    run("select pgadj.apply_changes('supply',%s,null,null,'{}','{1}')",(gen,))
    future=pool.submit(view,reader)
    blocked()
    run('commit')
    try:future.result(timeout=4)
    except psycopg2.Error as e:assert e.pgcode=='40001',e
    else:raise AssertionError('waiter must not cross generations in one snapshot')
    assert view(reader)==after[1:-1]
    reader.execute('execute checkview')
    assert reader.fetchall()==after[1:-1]
    print('PASS waiting reader retries on 40001, fresh and prepared reads see new generation')
    reader.execute('begin isolation level repeatable read')
    reader.execute('select txid_current_snapshot()')
    gen=signature()[0]
    run("select pgadj.apply_changes('supply',%s,null,null,'{38}')",(gen,))
    reject(q,'40001',reader)
    reader.execute('rollback')
    assert view(reader)==after[1:-1]
    print('PASS stale REPEATABLE READ snapshot cannot cross generations')
other.close()
db.close()
