"""Run in cluster.sh's private test instance. The raw driver uses Cypher text and parameters only."""
import sys,os,hashlib,time,random,json,statistics,collections
from pathlib import Path
import psycopg2
sys.path.insert(0,'../../cypher')
from parser import Parser

assert __debug__
mode=sys.argv[1]
root=Path('results')
def load(p): return json.loads(Path(p).read_text())
def write(name,d): (root/(name+'.json')).write_text(json.dumps(d,ensure_ascii=False,indent=1,default=str)+'\n')
def sha(b):return hashlib.sha256(b).hexdigest()
def digest(obj):return sha(json.dumps(obj,ensure_ascii=False,separators=(',',':')).encode())
q={p.stem:p.read_text() for p in Path('queries').glob('*.cypher')}
trees={k:Parser(v).query() for k,v in sorted(q.items())}
assert len(trees)==33
for p in Path('queries').glob('*.original'):assert Parser(p.read_text()).query()
write('grammar',{k:[c[0] for c in v] for k,v in trees.items()})
db=psycopg2.connect('')
db.autocommit=True
c=db.cursor()
def sql(s,p=None):
    c.execute(s,p)
    return c.fetchall() if c.description else []
def val(s,p=None):return sql(s,p)[0][0]
assert Path(val('show data_directory'))==Path(os.environ['PGDATA'])
assert Path(os.environ['PGHOST']).parent==Path.cwd()/'build'
sql("""create extension pgadj;create extension plpython3u;create extension pgadj_cypher;
    set pgadj.enable_vm=on;set pgadj.dense_layout=direct;set work_mem='8MB';
    set maintenance_work_mem='32MB';set max_parallel_workers_per_gather=0;
    set statement_timeout='90s'""")
def bind(g,cfg):return val("select pgadj.bind_cypher(%s,%s)",(g,json.dumps(cfg)))
def run(g,query,args={}):return [t[0] for t in sql('select * from pgadj.cypher(%s,%s,%s)',(g,query,json.dumps(args)))]
def explain(g,query,args={},analyze=True):return val('select pgadj.cypher_plan(%s,%s,%s,%s)',(g,query,json.dumps(args),analyze))
def rejects(f):
    try:f()
    except psycopg2.Error as e:
        assert e.pgcode=='22023',(e.pgcode,str(e))
        return
    raise AssertionError('invalid query accepted')

def smoke():
    sql("""create table places(vid bigint primary key,label_id integer not null,code bigint,title text,note text,stamp bigint);
           create table roads(eid bigint primary key,src bigint not null,dst bigint not null,type_id integer not null,cost bigint);
           insert into places select v,7,v+100,'P'||v,null,1 from generate_series(1,8) v;
           insert into roads values(1,1,2,17,5),(2,1,2,17,8),(3,2,3,17,7),(4,3,4,17,11),
           (5,1,5,17,9),(6,5,4,17,9),(7,4,4,17,8),(8,6,1,19,2),(9,2,6,17,7),(10,6,7,17,2)""")
    for table in ['places','roads']:sql('vacuum (freeze,analyze) '+table)
    val("select pgadj.create_graph_index('map','places','roads','C32',17,'cost','stamp',array['code','title','note'])")
    cfg=dict(labels={'Place':7},properties={'key':'code','name':'title','other':'note'},
             relationships={'ROAD':[{'id':17,'property':'fee'}],'BUS':[{'id':19,'property':'fee'}]})
    report={'grammar':len(trees)}
    rejects(lambda:bind('map',dict(cfg,properties={'key':'bogus'})))
    bind('map',cfg)
    a="MATCH (p:Place {key:$k})-[e:ROAD]->(t) RETURN t.name AS city,e.fee AS fee ORDER BY fee DESC,city"
    assert run('map',a,{'k':101})==[dict(city='P5',fee=9),dict(city='P2',fee=8),dict(city='P2',fee=5)]
    assert run('map',a,{'k':103})==[dict(city='P4',fee=11)]
    assert run('map',a,{'k':-1})==[]
    plan=explain('map',a,{'k':101})
    assert 'pgadj.expand_project' in plan['sql']
    assert explain('map',a,{'k':103})['cache_hit']
    assert run('map',"MATCH (p:Place {key:104})-[e:ROAD]-(t) RETURN count(*) AS n")==[{'n':3}]
    assert run('map',"MATCH (p:Place {name:$v}) RETURN p.key AS k",{'v':"x' OR true --"})==[]
    assert run('map',"MATCH (p:Place {key:102})<-[:ROAD]-(t) RETURN t.key AS k")==[{'k':101}]*2
    assert run('map',"MATCH (p:Place {key:101}),(t:Place {key:105}) RETURN EXISTS {MATCH (p)-[:ROAD]->(t)} AS yes")==[{'yes':True}]
    for bad in ['CREATE (:Place)','MATCH (x:Invalid) RETURN x.name','RETURN 1; RETURN 2',
                'MATCH (x:Place) RETURN x.missing','MATCH (x:Place) RETURN x.key AS a,x.name AS a',
                'MATCH (x:Place) RETURN missing','RETURN pg_sleep(5)','MATCH (x:Place)-[:NOPE]->(b) RETURN count(*)',a]:
        rejects(lambda:run('map',bad))
    report['binding']=['dynamic label/type','parameter reuse','missing seed','untrusted text','explicit errors','cache hit']
    write('binding',report)
    graph_checks(cfg,a,report)
    write('smoke',report)

def graph_checks(cfg,a,report):
    pattern="MATCH (p:Place {key:$k})-[:ROAD*1..4]-(x) WHERE x<>p WITH DISTINCT x RETURN x.key AS k ORDER BY k"
    assert run('map',pattern,{'k':101})==[{'k':x} for x in range(102,108)]
    rejects(lambda:run('map','MATCH (s:Place)-[:ROAD*1..3]-(t) RETURN count(*)'))
    assert run('map',"MATCH (p:Place {key:101})-[:ROAD]-(x)-[:ROAD]-(p) RETURN count(*) AS n")==[{'n':2}]
    assert run('map',"MATCH (p:Place {key:108}) OPTIONAL MATCH (p)-[:ROAD]->(t) RETURN t.name AS x")==[{'x':None}]
    report['expansion']=['distinct reachable set','parallel edge multiplicity','reject reused EID','optional null']
    distances=[]
    for direction in ['OUT','IN','BOTH']:
        adjacency=collections.defaultdict(set)
        for u,v in sql('select src,dst from roads where type_id=17'):
            if direction!='IN':adjacency[u].add(v)
            if direction!='OUT':adjacency[v].add(u)
        for u in range(1,9):
            dist={u:0}
            todo=[u]
            for v in todo:
                for w in adjacency[v]:
                    if w not in dist:dist[w]=dist[v]+1;todo.append(w)
            for limit in (-1,0,1,2,3,8):
                ans=sql("select pgadj.shortest_distance('map',%s,w,%s,17,%s) from generate_series(1,8) w",(u,direction,limit))
                expected=[(dist.get(w) if limit<0 or dist.get(w,9)<=limit else None,) for w in range(1,9)]
                assert ans==expected,(u,direction,limit,ans,expected)
                distances+=ans
    report['distance_cases']=len(distances)
    # A rolled back registration must not poison a prepared plan.
    sql('begin')
    bind('map',dict(cfg,properties=dict(cfg['properties'],name='note')))
    assert run('map',a,{'k':103})==[dict(city=None,fee=11)]
    sql('rollback')
    assert run('map',a,{'k':103})==[dict(city='P4',fee=11)]
    val("select pgadj.rebuild_graph('map')")
    rejects(lambda:run('map',a,{'k':103}))
    bind('map',cfg)
    assert run('map',a,{'k':103})==[dict(city='P4',fee=11)]
    report['cache']=['rollback','generation changed','rebind']
    print(report)

if mode=='smoke':smoke()


def social():
    graph=load('../g8/results/input.json')
    sql("""create table vertex(vid bigint primary key,label_id int not null,id bigint,
         firstname text,lastname text,gender text,birthday bigint,creationdate bigint,locationip text,
         browserused text,speaks text,email text,name text,url text);
         create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,property_value bigint)""")
    for name in ('vertex','edge'):
        path=Path('../ldbcprops/build/1.'+name[0])
        assert sha(path.read_bytes())==graph['files'][name[0]]
        with path.open() as f:c.copy_from(f,name)
    sql("""create unique index person_lookup on vertex(id) where label_id=1;
           create index fname_lookup on vertex(firstname) where label_id=1;
           create index country_lookup on vertex(name) where label_id=4""")
    for t in ('vertex','edge'):sql('vacuum (analyze) '+t)
    info=val("""select pgadj.create_graph_index('social','vertex','edge','C32',1,
                'property_value','creationdate',array['id','firstname','lastname'])""")
    assert info['build_vertex_roots']==graph['nodes'] and info['build_edge_roots']==graph['edges']
    labels=graph['labels']
    props={k:k.lower() for k in 'id firstName lastName gender birthday creationDate locationIP browserUsed name url'.split()}
    props.update(email=['email',';'],speaks=['speaks',';'])
    cfg=dict(labels=labels,properties=props,relationships={
        'KNOWS':[dict(id=1,property='creationDate')],'IS_LOCATED_IN':[dict(id=3),dict(id=6)],
        'HAS_INTEREST':[dict(id=2)],'STUDY_AT':[dict(id=5,property='classYear')],
        'WORK_AT':[dict(id=4,property='workFrom')],'IS_PART_OF':[dict(id=7)]})
    t0=time.perf_counter_ns()
    stats=bind('social',cfg)
    dt=(time.perf_counter_ns()-t0)/1e6
    write('schema',cfg)
    write('catalog',dict(binding=stats,registration_ms=dt,info=info,settings=dict(sql(
        "select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','fsync','max_parallel_workers_per_gather','pgadj.enable_vm','jit')"))))
    sql('checkpoint;set default_transaction_read_only=on')
    print('bound',graph['nodes'],graph['edges'],round(dt,2),'ms')

def graph_cases():
    # Existing G1–5 answers plus independent Heap reference for extensions.
    work=load('../g1/results/work.json')
    result=collections.defaultdict(list)
    for case in work:
        result[case['query']].append(dict(args={'u':case['original']},expected=[[case['reached']]]))
    pairs=dict(sql('select vid,id from vertex where label_id=1'))
    adj=collections.defaultdict(list)
    for a,b,t in sql('select src,dst,property_value from edge where type_id=1'):
        adj[a].append((b,'OUT',t))
        if b!=a:adj[b].append((a,'IN',t))
    for i,case in enumerate(work[:5]):
        u=case['vid']
        assert pairs[u]==case['original']
        dist={u:0}
        todo=[u]
        for x in todo:
            for y,_,_ in adj[x]:
                if y not in dist:todo.append(y);dist[y]=dist[x]+1
        v=sorted(y for y in todo if dist[y]==(i%4)+1)[0]
        friends=lambda x:{n for n,_,_ in adj[x]}
        t=sorted(z for _,_,z in adj[u])[len(adj[u])//2]
        for k in ('G6','G7','G12'):
            rows=[[pairs[y]] for y,d,ts in adj[u] if (k!='G6' or d=='IN') and (k!='G12' or ts>t)]
            result[k].append(dict(args=dict(u=pairs[u],**({'t':t} if k=='G12' else {})),expected=sorted(rows)))
        args=dict(u=pairs[u],v=pairs[v])
        result['G9'].append(dict(args=args,expected=[[v in friends(u)]]))
        result['G10'].append(dict(args=args,expected=sorted([pairs[y]] for y in friends(u)&friends(v))))
        result['G11'].append(dict(args=args,expected=[[dist[v]]]))
        result['IC13'].append(dict(args=dict(person1Id=pairs[u],person2Id=pairs[v]),expected=[[dist[v]]]))
    return result

def verify_case(k,case,rows):
    rows=[list(r) for r in rows]
    if k=='IC1':
        for row in rows:
            row[11]=sorted(row[11])
            row[12]=sorted(row[12])
    if k.startswith('G'):rows.sort()
    h=digest(rows)
    if h!=case['hash'] or len(rows)!=case['rows']:
        raise AssertionError((k,case['args'],h,case['hash'],len(rows),rows[:2]))
    return h

def plans():
    reference=load('../g8/results/cases.json')
    cases={k:reference[k] for k in ('IS3','IS1','IC11','IC1')}
    for k,items in graph_cases().items():
        cases[k]=[dict(args=x['args'],hash=digest(x['expected']),rows=len(x['expected'])) for x in items]
    assert len(cases)==16
    summaries={}
    for k,items in cases.items():
        checked=[]
        for i,case in enumerate(items):
            p=explain('social',q[k],case['args'])
            cols=p['columns']
            rows=run('social',q[k],case['args'])
            verify_case(k,case,[[r[x] for x in cols] for r in rows])
            checked.append(p)
        print(k,len(items),[z['op'] for z in p['operators']])
        summaries[k]=checked
        write('plans',summaries)
    write('cases',cases)
    return cases,summaries

if mode in ('sf1','bench'):
    social()
    inputs,plans_data=plans()


def benchmark(label,inputs,allplans):
    g8=load('../g8/results/business.json')['queries']
    controls=['IS1','IS3','IC1','IC11']
    for k in controls:sql('prepare control_'+k+' as '+g8[k])
    def control(k,p):
        keys={'IC1':['personId','firstName'],'IC11':['personId','countryName','workFromYear']}.get(k,['personId'])
        return sql('execute control_'+k+'('+','.join(['%s']*len(keys))+')',tuple(p[a] for a in keys))
    sql('prepare run_h as select * from pgadj.cypher(\'social\',$1,$2)')
    raw=[]
    warm=8
    nr=20
    def sample(k,i,arm):
        case=inputs[k][i]
        args=case['args']
        cols=allplans[k][i]['columns']
        start=time.perf_counter_ns()
        if arm=='sql':rows=control(k,args)
        else:
            data=sql('execute run_h(%s,%s)',(q[k],json.dumps(args)))
            rows=[[r[0][key] for key in cols] for r in data]
        dt=time.perf_counter_ns()-start
        return [k,i,arm,dt,verify_case(k,case,rows)]
    for n in range(warm+nr):
        rng=random.Random(9001+n//2)
        order=[(k,i) for k in inputs for i in range(len(inputs[k]))]
        rng.shuffle(order)
        series=[]
        for k,i in order:
            arms=['cypher','sql'] if k in controls else ['cypher']
            if rng.randrange(2)^(n%2):arms.reverse()
            for arm in arms:series.append(sample(k,i,arm))
        raw.append(series)
        if n%5==0:print(label,n)
    write(label,dict(warm=warm,formal=nr,samples=raw))
    for k in inputs:
        print(k,[round(statistics.mean(statistics.median(r[3] for s in raw[warm:] for r in s
            if r[:3]==[k,i,arm]) for i in range(len(inputs[k])))/1e6,3)
            for arm in (['cypher','sql'] if k in controls else ['cypher'])])

if mode=='bench':benchmark(os.getenv('H_LABEL','hot'),inputs,plans_data)
