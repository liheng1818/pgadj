"""No primary scalar, one derived field and a changed business key after VID reuse."""
import os,psycopg2
assert __debug__
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def one(sql):
    c.execute(sql)
    return c.fetchone()[0]
assert one("show data_directory")==os.environ['PGDATA']
c.execute("""create extension pgadj;load 'pgadj';set pgadj.enable_vm=on;
create table sensor(vid bigint primary key,label_id integer not null,serial bigint unique,
 value text,derived text generated always as (upper(value)) stored,zone text);
create table wire(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null);
insert into sensor(vid,label_id,serial,value,zone) select i,7,100+i,'cold','North' from generate_series(1,7)i;
insert into wire select i,1,i,4 from generate_series(2,7)i""")
c.execute("vacuum (freeze,analyze) sensor")
c.execute("vacuum (freeze,analyze) wire")
c.execute("""select pgadj.create_graph_index('meters','sensor','wire','W64',0,null,null,array['serial','derived','zone']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
values('meters','Meter','{7}','number','{number,status,area}','{serial,derived,zone}','','','{}')""")
def verify(cur,serial,expected,inline):
    sql="""select * from pgadj.cypher_native('meters',
       'MATCH (s:Meter {number:$k}) RETURN s.number,s.status,s.area','{k}'::text[],
       array[%s]::bigint[],'{}'::text[],'{}'::text[]) as x(serial bigint,d text,z text)"""
    cur.execute(sql,(serial,))
    assert cur.fetchall()==[(serial,expected,'North')]
    cur.execute("explain(analyze,format json,timing off) "+sql,(serial,))
    p=cur.fetchone()[0][0]['Plan']
    assert p['Vertex inline']==inline and p['Vertex heap']==(inline<4),(p['Vertex inline'],p['Vertex heap'])
def clean():
    c.execute('vacuum (index_cleanup on,disable_page_skipping true) sensor')
verify(c,101,'COLD',4)
other=psycopg2.connect('')
other.autocommit=True
r=other.cursor()
r.execute("load 'pgadj';set pgadj.enable_vm=on")
r.execute("begin isolation level repeatable read")
verify(r,101,'COLD',4)
c.execute("select pgadj.mutate('meters','vset','{1}','value','hot')")
assert one("select pgadj.node('meters',1)->'retained_mask'")==10
verify(c,101,'HOT',3)
clean()
verify(r,101,'COLD',3)
r.execute('commit')
clean()
verify(c,101,'HOT',4)
print('PASS F5 W64 no scalar, generated column invalidated across snapshots')
other.close();db.close()
