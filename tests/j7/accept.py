"""Fresh core-only cluster. The labels and queries here differ from the SF1 set."""
import json,os
from pathlib import Path
import psycopg2
from psycopg2.extras import register_composite
assert __debug__
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def run(sql,params=None):
    c.execute(sql,params)
    return c.fetchall() if c.description else []
assert run("show data_directory")==[(os.environ['PGDATA'],)]
run("create extension pgadj;load 'pgadj';set statement_timeout='15s';set pgadj.enable_vm=on")
assert run("select extname from pg_extension order by 1")==[('pgadj',),('plpgsql',)]
run("""create table vh(vid bigint primary key,label_id int not null,bid bigint not null,
      nick text,kind text,born bigint,lang text,unique(bid,label_id));
create table eh(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,v bigint);
insert into vh values
(1,7,31,'A','north',0,'zh;en'),(2,7,44,'B','north',1000,null),(3,7,55,'C','south',1000,null),
(4,7,66,'D','south',1000,null),(5,7,77,'E','east',1000,null),(6,7,88,NULL,'east',2000,null);
insert into eh values(1,1,2,4,8),(2,1,3,4,9),(3,2,4,4,10),(4,3,4,4,11),
 (5,4,5,4,null),(6,1,2,5,20),(7,2,1,5,30),(8,1,4,6,40),(9,2,2,5,7)""")
run('vacuum(freeze,analyze) vh')
run('vacuum(freeze,analyze) eh')
run("""select pgadj.create_graph_index('lab','vh','eh','C32',4,'v','born',array['bid','nick','kind']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
select 'lab',lbl,'{7}','key','{key,nick,born,lang}','{bid,nick,born,lang}',col,filter_,'{lang}'
from (values ('Peer','',''),('South','kind','south')) t(lbl,col,filter_);
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name,logical_type)
 values ('lab','ROAD',4,'Peer','Peer','weight','v',''),
 ('lab','SIDE',5,'Peer','Peer','weight','v','SIDE'),('lab','AUX',6,'Peer','Peer','weight','v','SIDE')""")
register_composite("pgadj.text_int_text",db)
def query(cy,cols='x bigint'):
    return "select * from pgadj.cypher_native('lab',$src$"+cy+"$src$,%s::text[],%s::bigint[],%s::text[],%s::text[]) as a("+cols+")"
params=(['p'],[31],['n'],['A'])
def result(cy,cols='x bigint',p=params):return run(query(cy,cols),p)
gates={x:[] for x in 'ABCDEFGH'}
def accept(g,name,ok):
    assert ok,name
    gates[g].append(name)
def reject(name,cy,cols='x bigint',p=params):
    try:result(cy,cols,p)
    except psycopg2.Error as e:
        assert e.pgcode in ('22023','0A000','42601','55000','22004'),(name,e.pgcode,e)
        gates['H'].append(name)
    else:raise AssertionError(name)

start='MATCH (origin:Peer {key:$p})'
one=start+'-[r:ROAD]->(a) '
accept('A','typed parameters and property alias',result(start+' WHERE origin.nick=$n RETURN origin.key')==[(31,)])
accept('A','UTF-8 list',result(start+' RETURN origin.lang','x text[]')==[(['zh','en'],)])
accept('A','discriminator',result(start+'-[:ROAD]->(a:South) RETURN a.key')==[(55,)])
accept('A','typed edge',sorted(result(one+'RETURN r.weight'))==[(8,),(9,)])
accept('A','different physical edge kinds',sorted(result(start+'-[:SIDE]->(x) RETURN x.key'))==[(44,),(66,)])
accept('A','arbitrary aliases',result(start+' WITH origin AS xxx MATCH (xxx)-[:ROAD]->(y) RETURN count(*)')==[(2,)])
accept('B','reverse optional expansion',result(start+' OPTIONAL MATCH (z)<-[:ROAD]-(origin) RETURN count(z)')==[(2,)])
accept('B','null extension with predicate',result(start+' OPTIONAL MATCH (origin)-[:ROAD]->(a) WHERE a.key>999 RETURN count(a)')==[(0,)])
accept('B','ordered limit',result(one+'RETURN a.key AS k ORDER BY k DESC LIMIT 1')==[(55,)])
accept('B','parallel and self loop',sorted(result("MATCH (s:Peer {key:44})-[:SIDE]-(a) RETURN a.key"))==[(31,),(31,),(44,)])
accept('B','EID exclusion',result(start+'-[:ROAD*2..2]-(x) RETURN count(*)')==[(2,)])
accept('B','zero hops',result(start+'-[:ROAD*0..0]->(a) RETURN a.key')==[(31,)])
accept('C','unwind repetitions',result('UNWIND [1,2,1] AS i WITH i,count(*) AS n RETURN i,n ORDER BY i','x bigint,n bigint')==[(1,2),(2,1)])
accept('C','sum filter',result(one+'WITH sum(r.weight) AS total WHERE total>12 RETURN total')==[(17,)])
accept('C','distinct vertices',result(start+'-[:ROAD*2..2]->(z) RETURN count(DISTINCT z)')==[(1,)])
accept('C','list reduce',result('WITH [1,2,3] AS z RETURN reduce(x=0,v IN z | x+v)')==[(6,)])
accept('C','empty aggregate',result('MATCH (x:Peer {key:999}) RETURN count(*)')==[(0,)])
accept('C','map and head',result(one+'WITH a,r ORDER BY a.key WITH head(collect({who:a,val:r.weight})) AS m RETURN m.who.key+m.val')==[(52,)])
accept('C','typed record list',result(one+'WITH a,r ORDER BY a.key RETURN collect([a.nick,r.weight,a.nick])','v pgadj.text_int_text[]')==[([('B',8,'B'),('C',9,'C')],)])
accept('D','calendar',result(start+' WITH datetime({epochMillis:origin.born}) AS t RETURN t.month+t.day')==[(2,)])
accept('D','pattern boolean',result(one+'RETURN count(*)')==[(2,)] and
       result(one+'WHERE (a)-[:ROAD]->() RETURN count(*)')==[(2,)])
accept('D','nested list',result('RETURN [n IN [2,1,4] WHERE n>1 | n+1]','v bigint[]')==[([3,5],)])
accept('D','case null',result('MATCH (x:Peer {key:88}) RETURN CASE WHEN x.nick IS NULL THEN 1 ELSE 0 END')==[(1,)])
accept('D','bound pattern expression',result(start+' RETURN size([(origin)-[:ROAD]->(z) WHERE z.key>50 | z.key])')==[(1,)])
path='MATCH p=allShortestPaths((x:Peer {key:31})-[:ROAD*0..]->(z:Peer {key:66})) '
accept('E','equal length alternatives',sorted(result(path+'RETURN [a IN nodes(p) | a.key]','x bigint[]'))==[([31,44,66],),([31,55,66],)])
accept('E','same node',result(path.replace('key:66','key:31')+'RETURN length(p)')==[(0,)])
accept('E','disconnected',result(path.replace('key:66','key:88')+'RETURN length(p)')==[])
accept('E','path edges',result(path+'RETURN length(p)')==[(2,),(2,)])
accept('E','two target depths',result(start+' MATCH (v:South) MATCH p=shortestPath((origin)-[:ROAD*1..4]->(v)) RETURN length(p) AS d ORDER BY d')==[(1,),(2,)])
accept('F','original one-arg path',run("select * from pgadj.cypher_native('lab','MATCH (n:Peer {key:31}) RETURN n.nick') as z(s text)")==[('A',)])
for tag,cy in [('early',one+'RETURN a.key'),('path',path+'RETURN length(p)')]:
    before=result(cy)
    run("set pgadj.enable_vm=off")
    accept('F',tag+' VM off',result(cy)==before)
    run("set pgadj.enable_vm=on")
run('prepare pipeline(bigint) as '+query(one+'RETURN a.key').replace('%s::text[]',"'{}'::text[]").replace("'{}'::text[]","'{p}'::text[]",1).replace('%s::bigint[]','array[$1]'))
for i,key in enumerate([31,66,88,31,44,55,31]):
    accept('G','prepared reuse '+str(i),sorted(run('execute pipeline(%s)',(key,)))==sorted(result(one+'RETURN a.key',p=(['p'],[key],[],[]))))
plan=run('explain(analyze,format json,timing off) execute pipeline(31)')[0][0][0]['Plan']
accept('G','native custom plan',plan['Custom Plan Provider']=='GraphExpandPipeline' and plan['Edges examined']==2)
reject('unknown node','MATCH (s:Absent {key:1}) RETURN s.key')
reject('unknown edge',start+'-[:FOO]->(x) RETURN x.key')
reject('unknown parameter',start+' RETURN $unknown')
reject('duplicate parameter',start+' RETURN origin.key',p=(['p'],[31],['p'],['x']))
reject('arity',start+' RETURN origin.key',p=(['p'],[],[],[]))
reject('expired scope',start+' WITH origin AS z RETURN origin.key')
reject('wrong type',one+'RETURN a.key','x text')
reject('wrong width',one+'RETURN a.key,a.nick')
reject('DML','CREATE (x:Peer {key:91}) RETURN x.key')
run('begin isolation level serializable')
reject('wrong isolation',one+'RETURN a.key')
run('rollback')
accept('H','rollback preserved heap',run('select count(*) from vh')==[(6,)])
Path('results/gates.json').write_text(json.dumps(gates,indent=2)+'\n')
print({k:len(v) for k,v in gates.items()})
