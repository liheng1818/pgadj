"""Crash only this harness's temporary, socket-only PG18 cluster."""
import supply
from supply import *
import subprocess
assert __debug__
root=Path(os.environ['PGHOST']).resolve()
data=root/'data'
bin=root/'usr/lib/postgresql/18/bin'
assert root.parent==(Path.cwd()/'build').resolve() and root.name.startswith('a-')
assert str(data)==os.environ['PGDATA'] and str(data)==run('show data_directory')[0][0]
assert run('show listen_addresses')==[('',)]
for option in ('fsync','synchronous_commit','full_page_writes'):
    assert run('show '+option)==[('on',)]
def interrupt():
    global db,c
    subprocess.run([bin/'pg_ctl','-D',data,'-m','immediate','-w','stop'],check=True)
    db.close()
    subprocess.run([bin/'pg_ctl','-D',data,'-l',root/'log','-w','start'],check=True)
    db=psycopg2.connect('')
    db.autocommit=True
    c=db.cursor()
    supply.db,supply.c=db,c
    run("load 'pgadj'; set statement_timeout='6s'")
    assert run("select pg_is_in_recovery()")==[(False,)]
def current():
    return run("select generation,graph_id,vi,ei,node,rxd,dense from pgadj.registry where name='supply'")[0]
def state():
    q="""MATCH (a:Asset {code:1})-[r:ROUTES]->(b:Asset)
    RETURN a.title AS a,r.cost AS cost,b.code AS b ORDER BY b,cost"""
    return run("select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(t text,n bigint,k bigint)",(q,))
def check(saved):
    assert saved==current()
    assert run("select (pgadj.graph_status('supply')->>'generation')::bigint")==[(saved[0],)]
    assert state()==[('published',101,11),('published',107,11),('published',111,12),('published',222,40)]
    assert run('select count(*) from assets where vid=40')==[(1,)]
    assert run('select count(*) from flows where eid=900')==[(1,)]
original=current()
run("""create temp table v(like assets);create temp table e(like flows);
    insert into v select * from assets where vid=1;update v set t='published';
    insert into e values(900,1,40,23,222)""")
run("checkpoint")
run("select pgadj.apply_changes('supply',%s,'v','e')",(original[0],))
saved=current()
assert saved[0]>original[0] and saved[1]==original[1]
interrupt()
check(saved)
print('PASS committed generation survives immediate shutdown and WAL recovery')
run('begin')
run("select pgadj.apply_changes('supply',%s,null,null,'{40}','{900}')",(saved[0],))
assert len(state())==3 and current()!=saved
# Force dirty pages of the still uncommitted generation to disk.
run('checkpoint')
interrupt()
check(saved)
print('PASS uncommitted generation rolled back after checkpoint and immediate shutdown')
db.close()
