"""From a dedicated, previously initialized tests/i cluster. Timings include
the client round trip and fetching all typed records. Never time EXPLAIN."""
import gzip, json, random, sys, time, os, hashlib
from pathlib import Path
sys.path.insert(0,str(Path.cwd()))
from check import session,templates,params,ref,canonical,digest
assert __debug__
here=Path(__file__).resolve().parent
db,c=session()
keys=['IS3']+['G'+str(j) for j in range(1,9)]
inputs=[(k,i) for k in keys for i in range(5)]
settings={}
for name in ("server_version","shared_buffers","work_mem","jit","max_parallel_workers_per_gather",
             "pgadj.enable_vm","pgadj.dense_layout","temp_tablespaces","fsync"):
    c.execute('show '+name)
    settings[name]=c.fetchone()[0]
j4=json.loads((here.parent/'j4/results/paired.json').read_text())
assert settings==j4['settings'],settings
print('Matched J4 settings',settings)
c.execute("""insert into pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
 values ('sfadj','Person','{1}','id','{id,firstName,lastName}','{id,fn,ln}'),
 ('sfadj','Message','{2,3}','id','{id}','{id}'),
 ('sfadj','Comment','{3}','id','{id}','{id}') on conflict do nothing;
 insert into pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name)
 values ('sfadj','KNOWS',1,'Person','Person','creationDate'),
        ('sfadj','HAS_CREATOR',2,'Message','Person','') on conflict do nothing""")
sql={}
for k in keys:
    cols='id bigint, fn text, ln text, created bigint' if k=='IS3' else 'x bigint'
    cy=templates[k]
    body="select * from pgadj.cypher_native('sfadj',$cy$"+cy+"$cy$,$1) as a("+cols+")"
    c.execute(f'prepare n{k}(bigint) as '+body)
    c.execute(f"prepare t{k}(text,jsonb) as select * from pgadj.cypher_rows('sfadj',$1,$2) as a({cols})")
    for i in range(5):
        p=json.loads(params(k,i))
        v=p['personId' if k=='IS3' else 'u']
        if 'depth' in p:assert ('*1..'+str(p['depth'])+']') in cy
        if 'direction' in p:assert p['direction']=='OUT' and ']->' in cy
        sql[k,i]=[(f'execute n{k}(%s)',(v,)),(f'execute t{k}(%s,%s)',(cy,params(k,i))),
                  (body.replace('$1','%s::bigint'),(v,))]

def walk(node):
    yield node
    for n in node.get("Plans",[]):yield from walk(n)

def sample(k,i,side):
    query,args=sql[k,i][side]
    start=time.perf_counter_ns()
    c.execute(query,args)
    rows=[list(r) for r in c.fetchall()]
    ns=time.perf_counter_ns()-start
    answer=canonical(k,rows)
    assert digest(answer)==digest(ref[f'{k}-{i}']),(k,i,side,str(answer)[:300],str(ref[f'{k}-{i}'])[:300])
    return ns,digest(answer)

def explain(k,i):
    q,p=sql[k,i][0]
    c.execute("explain (analyze,format json,timing off,buffers) "+q,p)
    obj=c.fetchone()[0][0]
    nodes=list(walk(obj['Plan']))
    x,=[z for z in nodes if z.get('Custom Plan Provider')=='GraphExpand']
    assert not any(z.get('Relation Name')=='e' or z['Node Type']=='Function Scan' for z in nodes)
    assert x['Actual Loops']==x['Seed scans']==1 and x['NODE routes']>0
    if k in keys[1:6]:
        assert x['Unique seed'] and x['Adjacency batches']>=0 and not any(z['Node Type']=='Sort' for z in nodes)
        assert x['Traversal']=='Distinct BFS' and x['Edge heap']==x['Vertex heap']==0
    else: assert x['Traversal']=='Relationship trail'
    return obj

for k in keys:
    for i in range(5):
        for s in range(3):sample(k,i,s)
        explain(k,i)
    print('J6-E verified',k)
if '--probe' in sys.argv:sys.exit()
if '--repeat' in sys.argv:
    paired=dict(settings=settings,warm=4,formal=21,rounds=[])
    for j in range(paired['warm']+paired['formal']):
        order=inputs.copy()
        random.Random(95342+j).shuffle(order)
        records=[]
        for k,i in order:
            times=[None,None]
            first=(inputs.index((k,i))+j)%2
            for side in (first,1-first):
                times[side],h=sample(k,i,side)
            records.append([k,i,first,*times,h])
        paired['rounds'].append(records)
        print('J6-G',j+1,[round(sum(r[n] for r in records)/1e6,2) for n in [3,4]])
    Path('build/j6-repeat.json').write_text(json.dumps(paired))
    sys.exit()
out=dict(settings=settings,cpus=sorted(os.sched_getaffinity(0)),warm=3,formal=7,rounds=[],
         columns=['query','input','order','J6_ns','legacy_typed_ns','J6_reparse_ns','hash'],
         sources={f:hashlib.sha256(Path(f).read_bytes()).hexdigest()
            for f in ['manifest.json','cases.json','neo-answers.json']+['../h/queries/'+k+'.cypher' for k in keys]})
for j in range(out['warm']+out['formal']):
    rng=random.Random(65000+j)
    order=inputs.copy()
    rng.shuffle(order)
    records=[]
    for k,i in order:
        times=[None]*3
        sides=[0,1,2]
        rng.shuffle(sides)
        for s in sides:times[s],h=sample(k,i,s)
        records.append([k,i,sides,*times,h])
    out['rounds'].append(records)
    print('J6-F',j+1, [round(sum(r[n] for r in records)/1e6,2) for n in [3,4,5]])
plans={f'{k}-{i}':explain(k,i) for k,i in inputs}
c.execute("select name,generic_plans,custom_plans from pg_prepared_statements where name like 'ng%' or name='nis3' order by name")
out['prepared']=c.fetchall()
with gzip.open('build/j6-plans.json.gz','wt') as f:json.dump(plans,f)
Path('build/j6-hot.json').write_text(json.dumps(out))
print('Verified',len(plans),'plans and',len(inputs)*out['formal']*3,'timed results')
