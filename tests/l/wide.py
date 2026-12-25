"""W64 slot boundaries and scalar-only coverage without text candidates."""
import os
import psycopg2
assert __debug__
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
c.execute("show data_directory")
assert c.fetchone()[0]==os.environ['PGDATA']
c.execute("""create extension pgadj; load 'pgadj';set pgadj.enable_vm=on;
create table points(vid bigint primary key,label_id int not null,stamp bigint);
create table links(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,val bigint);
insert into points select i,13,i*10 from generate_series(1,157)i;
insert into links values(1,77,78,1,3),(2,78,155,1,4)""")
c.execute("vacuum (freeze,analyze) points")
c.execute("vacuum (freeze,analyze) links")
c.execute("select pgadj.create_graph_index('wide','points','links','W64',1,'val','stamp')")
q="""select vid,stamp,ctid=pgadj.vertex_tid('wide',vid),pgadj.node('wide',vid)
     from points where vid in (76,77,153,154) order by vid"""
def check(cur,changed,dirty):
    cur.execute(q)
    rows=cur.fetchall()
    assert len(rows)==4
    blocks=[]
    for i,n,ok,node in rows:
        assert ok and n==(989 if changed else i*10) and node['offset']==128+(i%77)*104,(ok,n,i,node)
        assert node['cover_invalid']==dirty
        blocks.append((node['block'],node['offset'],node['slot'],node['edges']))
    assert blocks[0][0]+1==blocks[1][0]==blocks[2][0]==blocks[3][0]-1
    return blocks
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute("begin isolation level repeatable read")
before=check(r,False,False)
c.execute("select pgadj.mutate('wide','vset','{76,77,153,154}','stamp','989')")
assert check(r,False,True)==before==check(c,True,True)
r.execute('commit')
c.execute("vacuum (index_cleanup on) points")
assert check(c,True,False)==before
c.execute("select count(*) from pgadj.slot_history")
assert c.fetchone()==(0,)
print('PASS L15 W64 boundaries, stable 104-byte NODE and adjacency across snapshots')
other.close()
db.close()
