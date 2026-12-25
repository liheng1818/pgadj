"""Small openCypher write subset. Execute the original query text from a pinned checkout."""
import os,re,psycopg2,subprocess
from pathlib import Path
assert __debug__
root=Path(os.environ.get('OPENCYPHER_ROOT','../../../oc77')).resolve()
assert subprocess.check_output(['git','-C',root,'rev-parse','HEAD'],text=True).strip()=='007895aff5f33097d67b2e48a0a2babd6bd18590'
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
c.execute("show data_directory")
assert c.fetchone()[0]==os.environ['PGDATA']
c.execute("""create extension pgadj;load 'pgadj';
create table v(vid bigint primary key,label_id int not null,id bigint,num bigint, created bigint, name text,tag text, unique(id,label_id));
create table e(src bigint not null,dst bigint not null,eid bigint primary key,type_id int not null,created bigint);
insert into v(vid,label_id) values (1,1);
select pgadj._build('g','v'::regclass,'e'::regclass,null,'C32',1,'created','num',array['id','name','tag'],200);
select pgadj.mutate('g','vdelete',array[1]::bigint[]);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
select 'g',label,array[i],'id','{id,num,created,name}','{id,num,created,name}','','','{}'
from (values('A',1),('B',2),('C',3),('Label',4),('Movie',5),('Person',6),('L',7),('User',8)) as m(label,i);
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
values ('g','TYPE',1,'A','B','created','created'),('g','KNOWS',2,'A','B','created','created'),
('g','ACTED_IN',3,'Person','Movie','',''),('g','R',4,'User','User','','');""")
def scenario(s,k,counts,rows,sizes):
    path=root/'tck/features/clauses'/re.sub('[0-9]','',s).lower()/(s+'.feature')
    raw=subprocess.check_output(['git','-C',root,'show','HEAD:'+str(path.relative_to(root))],text=True)
    section=raw.split('Scenario: ['+str(k)+']')[1].split('Scenario:')[0]
    assert 'empty graph' in section
    sql=re.findall('"""(.*?)"""',section,re.S)
    c.execute("begin")
    for q in sql:
        c.execute("select * from pgadj.cypher_write('g',%s,'{}')",(q,))
        r=c.fetchone()
    assert r[:5]==counts and r[5]==rows,(s,k,r)
    c.execute("select (select count(*) from v),(select count(*) from e),(select count(created) from e)")
    assert c.fetchone()==sizes
    c.execute("rollback")
    # Exercise the same original statements through the unified record API.
    c.execute("begin")
    for q in sql:
        c.execute("select * from pgadj.cypher('g',%s) as t(value jsonb)",(q,))
        actual=[list(row) for row in c.fetchall()]
    assert actual==rows,(s,k,actual)
    c.execute("select (select count(*) from v),(select count(*) from e),(select count(created) from e)")
    assert c.fetchone()==sizes
    c.execute("rollback")
    print('PASS',s,k,r,sizes)
scenario('Create1',3,(1,0,0,0,0),[],(1,0,0))
scenario('Create1',4,(2,0,0,0,0),[],(2,0,0))
scenario('Merge5',1,(0,1,0,0,0),[[1]],(2,1,0))
scenario('Merge5',2,(0,0,0,0,0),[[1]],(2,1,0))
scenario('Merge5',3,(0,0,0,0,0),[[2]],(2,2,0))
scenario('Merge7',2,(0,1,0,0,0),[],(2,1,0))
scenario('Merge9',4,(0,0,0,0,0),[[42]],(1,0,0))
scenario('Merge9',2,(5,4,0,0,0),[],(5,4,0))
scenario('Merge6',1,(0,1,0,0,1),[],(2,1,0))
scenario('Merge7',1,(0,1,0,0,0),[],(2,1,0))
scenario('Remove1',1,(0,0,0,0,1),[[False]],(1,0,0))
scenario('Delete5',3,(0,0,2,0,0),[],(0,0,0))
scenario('Delete5',4,(0,0,0,2,0),[],(2,0,0))
