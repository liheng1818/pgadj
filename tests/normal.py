"""Normal (non-PGADJ_TEST) extension. Two graphs on disjoint heaps."""
from accept import *
import subprocess
assert 'pgadj_test_' not in subprocess.check_output(['nm','-D',str(root/'build/pgadj.so')],text=True)
rows("create extension pgadj")
rows('CREATE TABLE vertex'+Path('tests/fixture.sql').read_text().split('CREATE TABLE vertex',1)[1])
rows("""create schema another;
create table another.v (like vertex including all);
create table another.e (like edge including all);
insert into another.v select * from vertex;
insert into another.e select * from edge;""")
s=val("select pgadj.create_graph_index('social','vertex','edge')")
t=val("select pgadj.create_graph_index('second','another.v','another.e')")
# Independently measure store and primary-key accesses on a non-test binary.
# Sampling is outside the target statement. Each stats flush ends a transaction.
def counters():
    rows('select pg_stat_force_next_flush()')
    return rows("""select pg_stat_get_blocks_fetched(node),pg_stat_get_blocks_fetched(rxd),
               pg_stat_get_blocks_fetched(dense), pg_stat_get_numscans('vertex_pkey'::regclass),
               pg_stat_get_numscans('edge_pkey'::regclass),
               pg_stat_get_blocks_fetched(v),pg_stat_get_blocks_fetched(e)
               from pgadj.registry where name='social'""")[0]
def delta(before,after):
    return [b-a for a,b in zip(before,after)]
for fmt in ('C32','W64'):
    if fmt=='W64':val("select pgadj.rebuild_graph('social','W64')")
    assert val("select pgadj.node('social',1)->'edges'->0->>'dir'")=='OUT'
    runs=32
    a=counters()
    for _ in range(runs):
        assert val("select pgadj.node('social',3)") is None
    b=counters()
    for _ in range(runs):
        assert rows("select neighbor,eid,type_id,dir from pgadj.expand('social',1)")==[(2,1,1,'OUT')]
    c=counters()
    control,livepath=delta(a,b),delta(b,c)
    note('B11',test_hooks=False,layout=fmt,samples=runs,columns=['NODE','RXD','DENSE','v_pk_scans','e_pk_scans','v_heap','e_heap'],
         control=control,inline=livepath)
    assert control[:3]==[runs,runs,runs]
    assert livepath[:3]==[2*runs,runs,runs]
    assert livepath[3:5]==[0,0] and livepath[5:]==[runs,runs]
    assert control[3:]==[0,0,0,0]
assert val("select pgadj.rebuild_graph('social','C32')->>'layout'")=='C32'

assert len(objects())==10 and len(set(x[3] for x in objects()))==10
rows("create table third(n int); alter table third add column spare int; drop table third")
val("select pgadj.rebuild_graph('social')")
assert val("select pgadj.graph_status('second')")==t
rows("select pgadj.drop_graph_index('social')")
assert val("select pgadj.graph_status('second')")==t and len(inventory())==5
rows("update vertex set prop='ok'")
reject('A11','delete from another.e',{'55000'})
redo=cluster('immediate')
assert val("select pgadj.graph_status('second')")==t and len(inventory())==5
assert val("select pgadj.node('second',2)->'edges'->0->>'dir'")=='IN'
rows("select pgadj.drop_graph_index('second')")
rows("drop extension pgadj")
assert not objects()
note('A11',test_hooks=False,initial_members=10,remaining_after_single_drop=5,after_final_drop=0,
     unbound_heap_writable=True,other_guard_live=True,redo=redo)
(root/'build/normal.json').write_text(json.dumps(events,indent=2,ensure_ascii=False))
db.close()
