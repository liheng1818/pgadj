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
def changes(v):
    run("select pgadj.mutate('supply','vset',array[1]::bigint[],'t',%s)",(v,))
    run("select pgadj.mutate('supply','eset',array[1]::bigint[],'val',%s)",(str(len(v)),))
def verify():
    q="""MATCH (s:Asset {code:1})-[r:ROUTES]->(d:Asset) RETURN s.title,r.cost AS cost,d.code AS k ORDER BY k,cost"""
    a=run("select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(n text,c bigint,k bigint)",(q,))
    assert len(a)==503 and ('committed',9,11) in a and all(t[0]=='committed' for t in a)
    assert run("select count(*) from pgadj.expand('supply',40,'IN')")==[(500,)]
    assert run("select count(*) from flows where dst=40")==[(500,)]
    assert run("select pgadj.graph_status('supply')")[0][0]['generation']==2
run("create temp table stage(like flows);insert into stage select 1000+i,1,40,23,i,'crash' from generate_series(1,500)i")
run('checkpoint')
run("begin;select pgadj.mutate('supply','einsert',null,null,null,'stage')")
changes('committed')
run('commit')
interrupt()
verify()
print('PASS K8 replay WAL, Dense multi-page two directions, committed replacements')
run('begin')
changes('abort')
run("select pgadj.detach_delete('supply',array[1]::bigint[])")
run("checkpoint")
interrupt()
verify()
print('PASS K8 crash uncommitted DETACH with CHECKPOINT')
run("vacuum (freeze,analyze) pgadj.slot_history")
run("vacuum (freeze,analyze) flows")
verify()
print('PASS K8 vacuum after recovery')
db.close()
