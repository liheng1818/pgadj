import os,psycopg2
from pathlib import Path
d=psycopg2.connect('')
d.autocommit=True
c=d.cursor()
c.execute("show data_directory")
assert c.fetchone()[0]==os.environ['PGDATA']
c.execute("""create extension pgadj;load 'pgadj';
create table vertex(vid bigint primary key,id bigint not null, ts bigint,birthday bigint,label_id int not null,length int,image text, ip text,browser text,lang text,content text,fn text,ln text,gender text,speaks text,email text,title text,name text,url text,labels text,unique(id,label_id));
create table e(src bigint not null,dst bigint not null,eid bigint primary key,type_id int not null,ts bigint,memo text);
insert into vertex(vid,id,ts,label_id) values (1,101,10,1),(2,102,20,1);
insert into vertex(vid,id,label_id,labels) values(3,933,1,null),(4,111,5,'city'),(5,0,5,'country'),(6,1575,6,'university'),(7,0,6,'company'),(8,0,7,null),(9,1,7,null);insert into e values(1,2,1,1,123,null);""")
c.execute('vacuum (freeze,analyze) vertex')
c.execute('vacuum (freeze,analyze) e')
c.execute("select pgadj._build('sfadj','vertex'::regclass,'e'::regclass,null,'C32',1,'ts','ts',array['id','fn','ln'],20000)")
c.execute(Path("mapping.sql").read_text())
