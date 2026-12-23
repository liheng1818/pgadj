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
rows("select pgadj.drop_graph_index('second')")
rows("drop extension pgadj")
assert not objects()
note('A11',test_hooks=False,initial_members=10,remaining_after_single_drop=5,after_final_drop=0,
     unbound_heap_writable=True,other_guard_live=True,redo=redo)
(root/'build/normal.json').write_text(json.dumps(events,indent=2,ensure_ascii=False))
db.close()
