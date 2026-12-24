"""GraphExpand A–D. No PL/Python or legacy extension in this cluster."""
from common import *
from collections import Counter
import json
passed={k:[] for k in 'ABCD'}
plans={}

def check(group,name,ok):
    assert ok,(group,name)
    passed[group].append(name)

def reject(name,sql):
    try:
        rows(sql)
    except psycopg2.Error as e:
        assert e.pgcode in ("22023","0A000","42601","42804","55000","42704","42P01"),(name,e.pgcode,e)
        passed['D'].append(name)
    else: raise AssertionError(name)

def plan(name,sql):
    p=val('explain (analyze,format json,timing off) '+sql)[0]['Plan']
    plans[name]=p
    def walk(n):
        yield n
        for x in n.get('Plans',[]):yield from walk(x)
    nodes=list(walk(p))
    assert not any(n.get('Relation Name')=='links' or n['Node Type']=='Function Scan' for n in nodes)
    a,=[n for n in nodes if n.get('Custom Plan Provider')=='GraphExpand']
    return a

rows("""set pgadj.enable_vm=on;set pgadj.dense_layout=direct;
create table people(vid bigint primary key,label_id integer not null,id bigint,
 fn text,ln text,created bigint);
create table links(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,since bigint);
insert into people select i,case when i=300 then 8 else 7 end,case when i=261 then 260 else i end,
 case when i=2 then repeat('长',600) when i=3 then null else 'fn'||i end,'姓'||i,i
 from generate_series(1,300) i""")
E=[(1,i,17,2020+i%7) for i in range(2,192)]
E += [(2,i,17,i) for i in range(3,15)]+[(3,i,17,i) for i in range(4,12)]
E += [(i,i+1,17,i) for i in range(201,212)]
E += [(201,202,17,None),(202,202,17,4),(203,201,17,-2**63),(207,204,17,0),
      (209,208,17,5),(260,202,17,1),(261,202,17,2),(300,201,18,1),(1,2,17,-2**63),(1,3,17,None)]
c.executemany("insert into links values(%s,%s,%s,%s,%s)",[(j,*e) for j,e in enumerate(E,1)])
rows("vacuum(freeze,analyze) people")
rows("vacuum(freeze,analyze) links")
val("""select pgadj.create_graph_index('demo','people','links','C32',17,'since','created',
             ARRAY['id','fn','ln'])""")
register("demo","Person",[7],dict(id="id",firstName="fn",lastName="ln"))
register("demo","Comment",[8],dict(id="id"))
rows("""insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name)
 values('demo','KNOWS',17,'Person','Person','creationDate'),('demo','HAS_CREATOR',18,'Comment','Person','')""")
templates={k:Path('../h/queries/'+k+'.cypher').read_text() for k in ['IS3']+['G'+str(i) for i in range(1,9)]}
def query(k,n):
    return native(templates[k],'id bigint,fn text,ln text,since bigint' if k=='IS3' else 'x bigint',str(n)+'::bigint')
def nsql(t,cols='x bigint'):
    return native('MATCH '+t,cols)

check('A','core only',val("select count(*) from pg_extension where extname in ('age','pgadj_cypher','plpython3u')")==0)
check('A','point still works',val(nsql('(u:Person {id:201}) RETURN u.id'))==201)
check('A','anonymous cross-label',rows(query('G8',300))==[(201,)])
check('A','isolated seed',not rows(query('G7',250)))
check('A','missing seed count',rows(query('G1',400))==[(0,)])
check('A','prepared typed parameter',not rows("prepare j6(bigint) as "+native(templates['G7'],'x bigint','$1')))
for v in [201,202,250,201,250,202,1,201]:
    check('A','prepared '+str(v),rows('execute j6(%s)',(v,))==rows(query('G7',v)))
check('A','lateral rescan',rows(query('G7',260))==[(202,),(202,)] and plan('rescan',query('G7',260))['Seed scans']==2)
check('A','global distinct across seeds',val(query('G1',260))==1)
check('A','early termination',plan('limit',query('G7',1)+' limit 1')['Rows emitted']==1)
check('A','CTE',val('with a as ('+query('G8',300)+') select x from a')==201)

def paths(u,hi,d):
    for j,(a,b,t,_) in enumerate(E):
        if t!=17: continue
        if a==u and d!='IN':yield j,b
        if b==u and d!='OUT' and (a!=b or d=='IN'):yield j,a

def oracle(u,lo,hi,d,seen=frozenset()):
    if len(seen)>=lo: yield (260 if u==261 else u,len(seen))
    if len(seen)<hi:
        for j,v in paths(u,hi,d):
            if j not in seen: yield from oracle(v,lo,hi,d,seen|{j})

for d,head,tail in [('IN','<-','-'),('OUT','-','->'),('BOTH','-','-')]:
    for lo,hi in [(1,1),(2,2),(2,4),(1,5),(3,8),(1,8)]:
        pat=f'(u:Person {{id:201}}){head}[:KNOWS*{lo}..{hi}]{tail}(x)'
        got=rows(nsql('p='+pat+' RETURN x.id,length(p)','id bigint,n bigint'))
        expect=list(oracle(201,lo,hi,d))
        check('B',f'{d} trail {lo}..{hi}',Counter(got)==Counter(expect))
        check('B',f'{d} count {lo}..{hi}',val(nsql(pat+' RETURN count(*)'))==len(expect))
    for hi in range(1,9):
        pat=f'(u:Person {{id:201}}){head}[:KNOWS*1..{hi}]{tail}(x) WHERE u<>x WITH DISTINCT x RETURN count(*)'
        seen={201}
        for _ in range(hi):
            seen.update({v for u in list(seen) for _,v in paths(u,hi,d)})
        check('B',f'{d} reach {hi}',val(nsql(pat))==len(seen)-1)
for depth in [1,2,3,4,5,6,8]:
    pat='(u:Person {id:201})'+'-[:KNOWS]-()'*(depth-1)+'-[:KNOWS]-(x) RETURN x.id'
    sql=nsql(pat)
    check('B',f'fixed {depth}',Counter(rows(sql))==Counter((i,) for i,_ in oracle(201,depth,depth,'BOTH')))
    m=plan('fixed'+str(depth),sql)
    check('B',f'one scan {depth}',m['Max hops']==depth and m['Type steps']==depth and m['Traversal']=='Relationship trail')
check('B','EID rejection',plan('reject',nsql('(u:Person {id:201})-[:KNOWS*2..2]-(x) RETURN count(*)'))['Repeated EIDs rejected']>0)
check('B','mixed directions and types',rows(nsql('(:Comment {id:300})-[:HAS_CREATOR]->(:Person)<-[:KNOWS]-(x) RETURN x.id'))==[(203,)])
check('B','explicit wrong label',not rows(nsql('(:Comment {id:300})-[:HAS_CREATOR]->(x:Comment) RETURN x.id')))
check('B','all 64 layers allowed',val(nsql('(:Person {id:201})-[:KNOWS*64..64]->(x) RETURN count(*)'))==0)


for k in ['IS3','G1','G2','G3','G4','G5','G6','G7','G8']:
    sql=query(k,300 if k=='G8' else 1)
    expected=rows(sql)
    m=plan(k,sql)
    rows('set pgadj.enable_vm=off')
    check('C',k+' VM/heap parity',rows(sql)==expected)
    rows('set pgadj.enable_vm=on')
    if k=='IS3':
        want=rows('select p.id,p.fn,p.ln,l.since from links l join people p on p.vid=l.dst '
                  'where src=1 order by l.since desc,p.id')
        check('C','inline, escape, nullable and long names',expected==want)
        check('C','inline and TID',all(m[n]>0 for n in ['Vertex inline','Vertex heap','Edge inline','Edge heap']))
        check('C','dense',m['Dense routes']>0 and m['Dense leaves']>0)
    if k=='G2':
        check('C','XD',m['XD routes']>0 and m['NODE routes']>1)
    if k in ['G1','G2','G3','G4','G5']:
        check('C',k+' no attribute fetch',m['Vertex heap']==m['Edge heap']==0 and m['Traversal']=='Distinct BFS')
check('C','outbound single loop',rows(nsql('(:Person {id:202})-[:KNOWS]->(x) RETURN DISTINCT x.id ORDER BY id'))==[(202,),(203,)])
check('C','single edge left',sorted(rows(query('G6',202)))==[(201,),(201,),(202,),(260,),(260,)])
check('C','fixed chain final edge',
      Counter(rows(nsql('(:Comment {id:300})-[:HAS_CREATOR]->()-[r:KNOWS]->(x) RETURN r.creationDate')))==Counter([(201,),(None,)]))
# Uniqueness must be proven, not inferred from the model key.
register("demo","ByVID",[7],dict(id="vid"))
sql=native(templates["G2"].replace(":Person",":ByVID"),"x bigint","1::bigint")
fast=plan('unique',sql)
check('C','unique seed proof',fast['Unique seed'] and fast['Packed keys']>0 and fast['Adjacency batches']>0)
check('C','no duplicate sorting','"Node Type": "Sort"' not in json.dumps(plans['unique']))
check('C','non-unique key retains global count distinct',not plan('multiple',query('G1',260))['Unique seed'] and val(query('G1',260))==1)
check('C','single seed and general plan agree',val(sql)==val(query('G2',1)))
rows('set pgadj.enable_vm=off')
check('C','batch visibility fallback',plan('heap',sql)['Edge heap']==fast['Arcs examined'])
rows('set pgadj.enable_vm=on')
cycle=nsql('(u:Person {id:201})-[:KNOWS*1..3]-(x) WITH DISTINCT x RETURN count(*)')
check('C','source can be reached via parallel edges',val(cycle)==val(query('G3',201))+1 and plan('cycle',cycle)['Traversal']=='Relationship trail')
lower=nsql('(u:Person {id:201})-[:KNOWS*2..3]-(x) WHERE x<>u WITH DISTINCT x RETURN count(*)')
check('C','lower bound two forbids shortest-only pruning',plan('lower',lower)['Traversal']=='Relationship trail')
for name,pat in [('unknown relationship','(s:Person {id:1})-[:MISSING]->(x) RETURN x.id'),
                 ('zero hops','(s:Person {id:1})-[:KNOWS*0..2]->(x) RETURN x.id'),
                 ('65 hops','(s:Person {id:1})-[:KNOWS*1..65]->(x) RETURN x.id'),
                 ('unbounded','(s:Person {id:1})-[:KNOWS*]->(x) RETURN x.id'),
                 ('variable collision','(s:Person {id:1})-[:KNOWS]->(s) RETURN s.id'),
                 ('unknown property','(s:Person {id:1})-[:KNOWS]->(x) RETURN x.unknown'),
                 ('no seed key','(s:Person)-[:KNOWS]->(x) RETURN x.id'),
                 ('invalid projection','(s:Person {id:1})-[:KNOWS]->(x) RETURN s.id')]:
    reject(name,nsql(pat))
reject('wrong projected type',native(templates['G7'],'x text','1::bigint'))
for name,cmd in [('snapshot guard','begin isolation level serializable'),
                 ('guard disabled','begin;alter table links disable trigger pgadj_frozen'),
                 ('schema guard','begin;alter table links add column extra int'),
                 ('file identity','begin;update pgadj.registry set file_ids[4]=0::oid'),
                 ('stale edge model',"begin;delete from pgadj.edge_model where label='KNOWS'")]:
    if name in ('guard disabled','schema guard'):
        reject('DDL '+name,cmd)
        rows('rollback')
        cmd=cmd.replace('begin;', 'begin;alter event trigger pgadj_ddl_guard disable;')
    rows(cmd)
    reject(name,'execute j6(201)')
    rows('rollback')
check('D','reusable after rollback',rows('execute j6(201)')==rows(query('G7',201)))
Path('results/native.json').write_text(json.dumps(passed,indent=2)+'\n')
Path('results/plans.json').write_text(json.dumps(plans,indent=2)+'\n')
print('J6', {k:len(v) for k,v in passed.items()})
