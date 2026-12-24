"""Independent G7 and G8 databases on the same test server, one request at a time."""
import sys
sys.path.insert(0,'../ldbcprops')
from common import *
import pgquery,psycopg2
assert __debug__
mode=sys.argv[1]
assert mode in ('business','props','t0','t1','rt0','rt1','confirm','check0','check1','multi0','multi1')
top=mode.endswith(('0','1'))
arms=['B','G8'] if mode=='props' else ['G7','G8']
rounds=640 if mode.startswith("multi") else 320 if mode.startswith("check") else 160 if mode in ('rt0','rt1','confirm') else 80 if top else 60
prior=load('../g7/results/times.json')['meta']
assert graph==load('../ldbcprops/results/input.json') and cases==load('../ldbcprops/results/cases.json')
if top:
    ix=int(mode[-1]); manifest=load(f'../g1/results/input{ix}.json')
    work=load('../g1/results/work.json')
    if mode.startswith(('check','multi')):work=[x for x in work if x['query']=='G1']
    inputs=[(x['query'],x['case']-1) for x in work]
    bycase=dict(zip(inputs,work))
    queries={a:"select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from pgadj.bfs('social',$1,$2,$3,1)" for a,i in inputs}
else:
    kinds=['IS3','BN','IS1','IC11','IC1','BH'] if mode!='confirm' else ['IS3','BN','IC1','IC11']
    queries={a:prior['queries'][a]['g7'] for a in kinds}
    inputs=[(a,i) for a in kinds for i in range(len(cases[a]))]
if mode.startswith('rt'):
    queries={k:v.replace(',coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from',' from') for k,v in queries.items()}
refs={}
def connect(name):
    c=psycopg2.connect(host='127.0.0.1',port=os.environ['PGPORT'],dbname=name,sslmode='disable')
    c.autocommit=True
    assert os.sched_getaffinity(c.get_backend_pid())=={0,1}
    return c
def sql(c,stmt,ps=None):
    with c.cursor() as x:
        x.execute(stmt,ps)
        return x.fetchall() if x.description else []
def val(c,stmt,ps=None):return sql(c,stmt,ps)[0][0]
admin=connect('postgres')
assert Path(val(admin,'show data_directory'))==Path(os.environ['PGHOST'])/'data'==Path(os.environ['PGDATA'])
assert Path(os.environ['PGHOST']).parent==Path.cwd()/'build'
def build(arm):
    name='b_'+arm.lower()
    sql(admin,'create database '+name)
    c=connect(name)
    version="'g7'" if arm=='G7' else "'0.8.0'"
    sql(c,'create extension pgadj version '+version)
    assert val(c,"select probin from pg_proc where oid='pgadj.bfs(text,bigint,int,text,int)'::regprocedure")==('$libdir/pgadj7' if arm=='G7' else '$libdir/pgadj')
    sql(c,"""create extension pg_visibility;set pgadj.enable_vm=on;set work_mem='8MB';
       set maintenance_work_mem='32MB';set statement_timeout='180s';set max_parallel_workers_per_gather=0""")
    if arm!='G7':sql(c,'set pgadj.dense_layout=direct')
    edgecol='creationdate' if top else 'property_value'
    cols='' if top else ',name text,url text'
    sql(c,f"""create table vertex(vid bigint primary key,label_id int not null,{'personid' if top else 'id'} bigint,
         firstname text,lastname text,gender text,birthday bigint,creationdate bigint,locationip text,
         browserused text,speaks text,email text{cols});
         create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,{edgecol} bigint)""")
    for tab in ('vertex','edge'):
        k=tab[0]
        path=Path(os.environ.get('G4_INPUT','../g4/build'))/f'{ix}.{k}' if top else Path('build/1.'+k)
        assert sha(path.read_bytes())==(manifest['files'][path.name] if top else graph['files'][k])
        with path.open() as fp,c.cursor() as x:x.copy_from(fp,tab)
    if not top:
        sql(c,"""create unique index person_lookup on vertex(id) where label_id=1;
          create index fname_lookup on vertex(firstname) where label_id=1;
          create index country_lookup on vertex(name) where label_id=4""")
    for tab in ('vertex','edge'):sql(c,('vacuum (freeze,analyze,disable_page_skipping) ' if top else 'vacuum (analyze) ')+tab)
    sql(c,'checkpoint')
    extra=(",array['personid','firstname','lastname']" if top else ",array['id','firstname','lastname']") if arm=='G8' else ''
    start=time.perf_counter_ns()
    info=val(c,f"select pgadj.create_graph_index('social','vertex','edge','C32',1,'{edgecol}','creationdate'{extra})")
    build_ms=(time.perf_counter_ns()-start)/1e6
    assert info['coverage'] and info['vertex_coverage'] and bool(info.get('node_include'))==(arm=='G8')
    sizes=list(sql(c,"select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry")[0])
    settings=dict(sql(c,"select name,setting from pg_settings where name=any(%s)",(list(prior['settings']),)))
    assert settings==prior['settings']
    vis={t:list(sql(c,"select count(*),count(*) filter (where all_visible) from pg_visibility_map(%s::regclass)",(t,))[0]) for t in ['vertex','edge']}
    if not top:
        assert vis==prior['visibility']
        assert sizes==(prior['store_bytes'] if arm=='G7' else load('results/phaseC.json')['meta']['store_bytes'])
    sql(c,"checkpoint;set default_transaction_read_only=on")
    for k,q in queries.items():sql(c,'prepare q_'+k+' as '+q)
    print(arm,info['build_vertex_roots'],info['build_edge_roots'],sizes,vis)
    return c,dict(settings=settings,visibility=vis,sizes=sizes,info=info,build_ms=build_ms)
con={};meta={}
for k in (arms[::-1] if mode.startswith('multi') else arms):con[k],meta[k]=build(k)
meta={k:meta[k] for k in arms}
admin.close()
assert meta[arms[0]]['visibility']==meta[arms[1]]['visibility']
def params(a,i):
    if not top:return pgquery.vals(a,cases[a][i]['args'])
    z=bycase[a,i]
    return (z['vid'],z['depth'],z['dir'])
def execute(c,a,i,explain=False):
    args=params(a,i)
    pre='explain (analyze,buffers,format json,timing off) ' if explain else ''
    return sql(c,pre+'execute q_'+a+'('+','.join(['%s']*len(args))+')',args)
def verify(a,i,res):
    if not top:return validate(a,i,res)
    assert res==refs[a,i]
    return bycase[a,i]['answer']
for a,i in inputs:
    for k,c in con.items():
        if top:
            ans=sql(c,"select * from pgadj.bfs('social',%s,%s,%s,1)",params(a,i))
            assert sha(str(sorted(ans)).encode())==bycase[a,i]['answer']
            refs[a,i]=[(len(ans),sum(x for x,d in ans),sum(d for x,d in ans))]
            if mode.startswith('rt'):refs[a,i]=[(len(ans),)]
        verify(a,i,execute(c,a,i))
data=dict(mode=mode,meta=meta,queries=queries,affinity=sorted(os.sched_getaffinity(0)),begin=state(),rounds=[])
# Independent follow-up for short, scheduler-sensitive requests. Rotate
# both PostgreSQL backends after 80 rounds, alternating connection order.
def rotate(block):
    for c in con.values():c.close()
    for k in (arms[::-1] if block%2 else arms):
        c=con[k]=connect('b_'+k.lower())
        sql(c,"load '$libdir/"+('pgadj7' if k=='G7' else 'pgadj')+"'")
        sql(c,"set pgadj.enable_vm=on;set work_mem='8MB';set max_parallel_workers_per_gather=0;set default_transaction_read_only=on")
        assert dict(sql(c,"select name,setting from pg_settings where name=any(%s)",(list(prior['settings']),)))==prior['settings']
        for a,q in queries.items():sql(c,'prepare q_'+a+' as '+q)
    record=dict(pids=[con[k].get_backend_pid() for k in arms],warm_checks=0)
    for j in range(12):
        for a,i in inputs:
            for k in (arms if j%2 else arms[::-1]):
                verify(a,i,execute(con[k],a,i))
                record['warm_checks']+=1
    data.setdefault('rotations',[]).append(record)
for phase,n in [('warm',12),('main',rounds)]:
    for rep in range(n):
        if mode.startswith('multi') and phase=='main' and rep%80==0:rotate(rep//80)
        rng=random.Random(87193+rep//2+int(phase=='main')*5000+rounds)
        order=inputs[:];rng.shuffle(order);obs=[]
        for a,i in order:
            keys=arms[:];rng.shuffle(keys)
            if rep%2:keys.reverse()
            for k in keys:
                t=time.perf_counter_ns()
                result=execute(con[k],a,i)
                dt=time.perf_counter_ns()-t
                obs.append([a,i,k,dt,verify(a,i,result)])
        data['rounds'].append(dict(phase=phase,rep=rep,obs=obs))
        if rep%10==9:print(mode,phase,rep+1)
data['end']=state()
assert data['begin']['memory.events']==data['end']['memory.events']
details=[]
for a,i in inputs:
    for k in arms:
        c=con[k]
        plan=execute(c,a,i,True)[0][0][0]
        stats=val(c,'select pgadj.last_scan()')
        assert plan['Plan']['Actual Rows']==(1 if top else cases[a][i]['rows'])
        details.append(dict(query=a,i=i,arm=k,stats=stats,plan=plan))
save('results/'+mode+'.json',data)
save('results/'+mode+'-plans.json',details)
print('max shared reads',max(z['plan']['Plan']['Shared Read Blocks'] for z in details))
for x in con.values():x.close()
