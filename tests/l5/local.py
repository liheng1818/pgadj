"""Direct leaf and many logical keys in the same immutable leaf."""
from driver import *
assert __debug__
run("create temp table changes(like flows);insert into changes select 50000+i,3,i,23,i from generate_series(4,163)i")
run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")
def same(v):
    assert run("select eid,neighbor,visible_tid from pgadj.expand('supply',%s,'OUT') order by eid",(v,))==run('select eid,dst,ctid from flows where src=%s order by eid',(v,))
def edit(op,ids):
    got=run("select pgadj.mutate('supply',%s,%s::bigint[],'val','42')",(op,ids))[0][0]
    assert got['changed']==len(ids),got
    print(op,len(ids),got)
    return got['scanned_arcs']
def direct():
    node=run("select pgadj.node('supply',3)")[0][0]
    assert node['dense'][1]==65535,node['dense']
    same(3)
direct()
assert edit('eset',[50020])<32
direct()
assert edit('eset',list(range(50050,50019,-1)))<600
direct()
edit('edelete',list(range(50016,50026)))
direct()
print("PASS direct leaf update and multi-delete")
for op in ['eset','edelete']:
    assert edit(op,list(range(32,0,-1)))<800
    same(1)
print("PASS shared leaf batched changes within 20k arcs")
assert edit('eset',[101,3801,9999])<2000
same(1)
print("PASS cross-leaf localized writes")

# One shared OUT/IN page and both incidences of a self loop.
run("""truncate changes;insert into changes select 60000+i,6,i,23,i from generate_series(300,379)i;
insert into changes select 61000+i,i,6,23,i from generate_series(300,379)i;
insert into changes values(62000,6,6,23,7)""")
run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")
def pair():
    node=run("select pgadj.node('supply',6)")[0][0]
    assert node['dense'][1]==65535
    same(6)
    assert run("select eid,neighbor,visible_tid from pgadj.expand('supply',6,'IN') order by eid")==run("select eid,src,ctid from flows where dst=6 order by eid")
    return node['dense'][0]
def retired(block):
    assert run("select count(*) from pgadj.retired_leaf where block=%s",(block,))==[(1,)]
old=pair()
edit('eset',[60300,60301,61304,61305,62000])
retired(old)
old=pair()
edit('edelete',[60300,61305,62000])
retired(old)
old=pair()
run("truncate changes;insert into changes values (63000,6,6,23,12),(63001,6,333,23,12),(63002,367,6,23,12)")
run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")
retired(old)
pair()
print("PASS paired direct leaf, shared OUT/IN edits, delete, insert, self loop, retirement")
