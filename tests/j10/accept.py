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
run('insert into vh(vid,label_id,bid,born) select i,8,i,500 from generate_series(7,156) i')
run('insert into eh select i,1,2,7,0 from generate_series(10,1109) i')
run('insert into eh values(1110,3,2,7,0)')
run('vacuum(freeze,analyze) vh')
run('vacuum(freeze,analyze) eh')
run("""select pgadj.create_graph_index('lab','vh','eh','C32',4,'v','born',array['bid','nick','kind']);
insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
select 'lab',lbl,'{7}','key','{key,nick,born,lang}','{bid,nick,born,lang}',col,filter_,'{lang}'
from (values ('Peer','',''),('South','kind','south')) t(lbl,col,filter_);
insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name,logical_type)
 values ('lab','LINK',7,'Peer','Peer','weight','v',''),('lab','ROAD',4,'Peer','Peer','weight','v',''),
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
accept('H','rollback preserved heap',run('select count(*) from vh where label_id=7')==[(6,)])
def trace(cy,cols):
    return run('explain(analyze,format json,timing off) '+query(cy,cols),params)[0][0][0]['Plan']
def compare(group,name,cy,cols,token=None,expected=None):
    gates.setdefault(group,[])
    run('set pgadj.enable_frontier_paths=off')
    control=result(cy,cols)
    run('set pgadj.enable_frontier_paths=on')
    # Exercise the ranked plan as well as the original path-specific guards.
    ranked=result(cy,cols)
    assert ranked==control,(name,ranked,control)
    run('set pgadj.enable_graph_costs=off')
    trial=result(cy,cols)
    plan=trace(cy,cols)
    run('set pgadj.enable_graph_costs=on')
    assert trial==control and (expected is None or trial==expected),(name,trial,control,expected)
    assert token is None or token in plan['Operators'],(name,plan)
    accept(group,name,True)
    return plan
bag=start+' WITH [origin,origin,origin,origin,origin,origin,origin,origin] AS bag UNWIND bag AS a '
ordered=bag+'MATCH (a)-[:ROAD]->(b:Peer) WHERE b.born<=1000 RETURN b.born AS z,b.key AS k ORDER BY z DESC,k DESC LIMIT '
cols='z bigint,k bigint'
run('create index wrong_partial on vh(born) where label_id=8')
p=compare('I','unsafe partial index rejected',ordered+'4',cols,None,[(1000,55)]*4)
assert p['Property range rows']==0
run('create index all_times on vh(born,bid)')
p=compare('I','secondary ties and repeated sources',ordered+'9',cols,'OrderedPropertyExpand',[(1000,55)]*8+[(1000,44)])
assert p['Ordered stops']==1
compare('I','strict cutoff',ordered.replace('<=','<')+'1',cols,'OrderedBudgetFallback',[])
compare('I','discard partial TopK on scan budget',ordered.replace('b:Peer','b:South')+'12',cols,'OrderedBudgetFallback',[(1000,55)]*8)
run('drop index all_times')
run('create index peer_times on vh(born desc) where label_id=7')
compare('I','reversed comparison and scan direction',ordered.replace('b.born<=1000','1000<=b.born').replace('z DESC','z ASC')+'1',cols,'OrderedPropertyExpand',[(1000,55)])
compare('I','short range EOF',ordered+'16',cols,'OrderedPropertyExpand')
run('set pgadj.enable_vm=off')
compare('I','property expansion with VM off',ordered+'3',cols,'OrderedPropertyExpand')
run('set pgadj.enable_vm=on')

fork=bag+' MATCH (a)-[:ROAD]->(mid), (mid)-[:ROAD]->(dest:Peer {key:66}) '
compare('J','key pivot multiplicity',fork+'RETURN count(*)','n bigint','ReverseKeyExpand',[(16,)])
compare('J','key pivot no match',fork.replace('66','999')+'RETURN count(*)','n bigint','ReverseKeyExpand',[(0,)])
compare('J','EID trail across pivot',fork.replace(']->(dest',']-(dest').replace('66','31')+'RETURN count(*)','n bigint','ReverseKeyExpand',[(0,)])
compare('J','third arm resumes with both used edges',fork+', (mid)-[:ROAD]-(other) RETURN count(*)','n bigint','ReverseKeyExpand',[(0,)])
compare('J','source dependent key stays forward',fork.replace('66','a.key')+'RETURN count(*)','n bigint',None,[(0,)])
pair=start+' MATCH (d:Peer {key:66}) WITH d,[origin,origin,origin,origin,origin,origin,origin,origin] AS xs UNWIND xs AS a '
two=pair+' MATCH (a)-[:ROAD]->(mid), (mid)-[:ROAD]->(dest) WHERE mid.key>45 AND dest IN [d,d] '
p=compare('K','duplicate IN anchors',two+'RETURN count(*)','n bigint','ReverseSetExpand',[(8,)])
assert p['Reverse anchors']==1 and p['Early predicate rejects']>0
compare('K','empty IN set',two.replace('[d,d]','[]')+'RETURN count(*)','n bigint','ReverseSetExpand',[(0,)])
compare('K','compare after binding source',two.replace('mid.key>45','mid.key>a.key')+'RETURN count(*)','n bigint','ReverseSetExpand',[(16,)])
p=compare('K','dependent IN list stays forward',two.replace('[d,d]','[a,d]')+'RETURN count(*)','n bigint',None,[(8,)])
assert 'ReverseSetExpand' not in p['Operators']

check_edge=bag+'MATCH (a)-[r:ROAD]->(b) WHERE r.weight>8 RETURN count(b) '
run('create index wrong_edge on eh(v) where type_id=5')
p=compare('L','reject wrong edge predicate',check_edge,'n bigint',None,[(8,)])
assert not p['Property range rows']
run('create index road_cost on eh(v desc) where type_id=4')
compare('L','directed edge range',check_edge,'n bigint','EdgePropertyFilter',[(8,)])
compare('L','inclusive bound',check_edge.replace('>8','>=8'),'n bigint','EdgePropertyFilter',[(16,)])
compare('L','empty range',check_edge.replace('>8','>9000'),'n bigint','EdgePropertyFilter',[(0,)])
compare('L','incoming and SUM',check_edge.replace('key:$p','key:66').replace(')-[r:ROAD]->',')<-[r:ROAD]-').replace('count(b)','sum(r.weight)'),'n bigint','EdgePropertyFilter',[(168,)])
compare('L','recheck endpoint label',check_edge.replace('(b)','(b:South)',1).replace('>8','>1'),'n bigint','EdgePropertyFilter',[(8,)])
p=compare('L','undirected stays on adjacency',check_edge.replace(']->',']-'),'n bigint',None,[(8,)])
assert 'EdgePropertyFilter' not in p['Operators']
compare('L','null edge value excluded',check_edge.replace('key:$p','key:66').replace('>8','>0'),'n bigint','EdgePropertyFilter',[(0,)])

fold=start+' MATCH (goal:Peer {key:66}) WITH origin,collect(goal) AS allowed OPTIONAL MATCH (origin)-[:ROAD]->(z)-[:ROAD]->(p) WHERE p IN allowed WITH origin, count(z) AS n RETURN n'
def folded(name,cy,n):
    p=compare('M',name,cy,'n bigint','GroupedTrailCount',[(n,)])
    assert p['Reduced groups']==1
folded('two paths to one endpoint',fold,2)
folded('optional group preserved',fold.replace('key:66','key:77'),0)
folded('reverse spelling',fold.replace('(origin)-[:ROAD]->(z)-[:ROAD]->(p)','(p)<-[:ROAD]-(z)<-[:ROAD]-(origin)'),2)
folded('three edges',fold.replace('key:66','key:77').replace('->(p)','->(x)-[:ROAD]->(p)'),2)
folded('same EID excluded',fold.replace('key:66','key:31').replace(']->(p)',']-(p)'),0)
folded('single step',fold.replace('key:66','key:44').replace('(z)-[:ROAD]->(p)','(p)').replace('count(z)','count(p)'),1)
run('set pgadj.enable_vm=off')
folded('group cursor heap path',fold,2)
run('set pgadj.enable_vm=on')
p=compare('M','distinct count stays generic',fold.replace('count(z)','count(DISTINCT p)'),'n bigint',None,[(1,)])
assert p['Reduced groups']==0
p=compare('M','count star retains optional row',fold.replace('key:66','key:77').replace('count(z)','count(*)'),'n bigint',None,[(1,)])
assert p['Reduced groups']==0

batch='MATCH (s:Peer), (goal:Peer {key:66}) WITH s,collect(goal) AS targets OPTIONAL MATCH (s)-[:LINK]->(x)-[:ROAD]->(y) WHERE y IN targets WITH s,count(y) AS n RETURN s.key AS k,n ORDER BY k'
expected=[(31,1100),(44,0),(55,1),(66,0),(77,0),(88,0)]
run("set work_mem='65kB'; set pgadj.enable_trail_batch=on")
p=compare('N','parallel edges across batch boundaries',batch,cols,'BatchByVertex',expected)
assert p['Trail batches']==2 and p['Reduced groups']==6
run("set pgadj.enable_trail_batch=off")
compare('N','same counts without batching',batch,cols,'GroupedTrailCount',expected)
run("set pgadj.enable_trail_batch=on;reset work_mem")
p=compare('N','same kind forces trail check',batch.replace('LINK','ROAD'),cols,'GroupedTrailCount')
assert p['Trail batches']==0
compare('N','batch with longer tail',batch.replace('key:66','key:77').replace('->(y)','->(z)-[:ROAD]->(y)'),cols,'BatchByVertex',expected)
p=compare('O','text literal at heap seed','MATCH (p:Peer {nick:$n}) RETURN p.key','v bigint',None,[(31,)])
assert p['Seed heap rows']==6 and p['Seed text rejects']==5
compare('O','keep label discriminator','MATCH (p:South {nick:$n}) RETURN count(*)','v bigint',None,[(0,)])
compare('O','null strings do not match','MATCH (p:Peer {nick:""}) RETURN count(*)','v bigint',None,[(0,)])
sub='MATCH (p:Peer {key:66}) WITH p MATCH (a:Peer)-[:ROAD]->(z) WHERE z IN [p,p] RETURN a.key AS k ORDER BY k'
compare('O','bound list pivot deduplicated',sub,'v bigint','BoundSetScan',[(44,),(55,)])
compare('O','bound list filter on both ends',sub.replace('a:Peer','a:South').replace('->(z)','->(z:South)'),'v bigint','BoundSetScan',[(55,)])
q='MATCH (a:Peer) WITH a,1 AS score RETURN a.nick AS n,score ORDER BY score DESC,a.key ASC LIMIT 2'
p=compare('O','equal first key and late field',q,'n text,score bigint',None,[('A',1),('B',1)])
assert p['TopK bypassed projections']>0

run('create index link_cost on eh(v) where type_id=7')
flood=check_edge.replace('key:$p','key:55').replace('ROAD','LINK').replace('>8','>=0')
p=compare('P','broad edge range restarts before grouping',flood,'n bigint','EdgeBudgetFallback',[(8,)])
assert p['Budget fallbacks']==1
p=compare('P','high-degree reverse seed rejected',fork.replace('[:ROAD]->(dest:Peer {key:66})','[:LINK]->(dest:Peer {key:44})')+'RETURN count(*)','n bigint','ReverseBudgetFallback',[(8,)])
assert p['Budget fallbacks']==1
p=compare('P','tiny frontier stays forward',ordered.replace(',origin'*7,'')+'1',cols,None,[(1000,55)])
assert p['Sampled sources']==p['Property range rows']==0
p=compare('P','empty frontier preserved',ordered.replace('key:$p','key:999')+'1',cols,None,[])
assert p['Set probes']==0
run('drop index peer_times')
p=compare('P','index removed between executions',ordered+'3',cols,None,[(1000,55)]*3)
assert p['Property range rows']==0

Path('results/gates.json').write_text(json.dumps(gates,indent=2)+'\n')
print({k:len(v) for k,v in gates.items()})
