"""Crash only this harness's temporary, socket-only PG18 cluster."""
import driver
from driver import *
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
    driver.db,driver.c=db,c
    run("load 'pgadj'; set statement_timeout='6s'")
    assert run("select pg_is_in_recovery()")==[(False,)]
def modify(v):
    run("select pgadj.mutate('supply','eset','{25001}','val',%s)",(str(v),))
    run("select pgadj.mutate('supply','vset',array(select generate_series(1,500)::bigint),'stamp',%s)",(str(v),))
def verify():
    g=run("select pgadj.dense_info('supply',10002,23)")[0][0]['groups'][0]
    assert g['first']==0 and g['physical']==10000
    assert run("select count(*) from assets where vid<=500 and stamp=55 and ctid=pgadj.vertex_tid('supply',vid)")==[(500,)]
    assert run("select count(*) from pgadj.expand('supply',1,'OUT',37)")==[(19970,)]
    assert run("select f.val from pgadj.expand('supply',10002,'IN',23) x join flows f on f.ctid=x.visible_tid where x.eid=25001")==[(55,)]
    assert run("select count(*) from flows")==[(29970,)]
run("checkpoint")
run("begin")
modify(55)
run("select pgadj.mutate('supply','edelete',array(select generate_series(1,30)::bigint))")
run("commit")
interrupt()
verify()
print('PASS replay of committed path, batch TID and topology changes')
run("begin")
modify(66)
run("select pgadj.mutate('supply','edelete',array(select generate_series(31,90)::bigint))")
run("checkpoint")
interrupt()
verify()
print('PASS checkpoint with uncommitted paths, TID changes and routing batch')
db.close()
