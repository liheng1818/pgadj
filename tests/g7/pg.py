import sys
sys.path.insert(0,'../ldbcprops')
import point
from common import *
import psycopg2,pgquery
db=psycopg2.connect(host='127.0.0.1',port=os.environ['PGPORT'],dbname='postgres',connect_timeout=8,sslmode='disable')
db.autocommit=True
assert os.sched_getaffinity(db.get_backend_pid())=={0,1}
def sql(q,params=None):
    with db.cursor() as c:
        c.execute(q,params)
        return c.fetchall() if c.description else []
def val(q,params=None):return sql(q,params)[0][0]
assert Path(val('show data_directory'))==Path(os.environ['PGDATA'])==Path(os.environ['PGHOST'])/'data'
assert Path(os.environ['PGHOST']).parent==Path.cwd()/'build' and val('show listen_addresses')=='127.0.0.1'
sql("""create extension pgadj;create extension pg_visibility;
 set pgadj.enable_vm=on;set work_mem='8MB';set maintenance_work_mem='32MB';set statement_timeout='120s';
 set max_parallel_workers_per_gather=0;
 create table vertex(vid bigint primary key,label_id int not null,id bigint,firstName text,lastName text,
     gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text,name text,url text);
 create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,property_value bigint)""")
meta={'driver':psycopg2.__version__}
for k in ('vertex','edge'):
    f=Path('build/1.'+k[0])
    assert sha(f.read_bytes())==graph['files'][k[0]]
    with f.open() as fp,db.cursor() as c:c.copy_from(fp,k)
sql("""create unique index person_lookup on vertex(id) where label_id=1;
 create index fname_lookup on vertex(firstname) where label_id=1;
 create index country_lookup on vertex(name) where label_id=4""")
for h in ('vertex','edge'):sql('vacuum (analyze) '+h)
meta['counts']=[val('select count(*) from '+h) for h in ['vertex','edge']]
assert meta['counts']==[graph['nodes'],graph['edges']]
meta['visibility']={k:sql("select count(*),count(*) filter (where all_visible) from pg_visibility_map(%s::regclass)",(k,))[0] for k in ('vertex','edge')}
sql('checkpoint')
info=val("select pgadj.create_graph_index('social','vertex','edge','C32',1,'property_value','creationdate')")
assert info['coverage'] and info['vertex_coverage']
meta['graph']=info
meta['store_bytes']=sql('select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry')[0]
meta['settings']=dict(sql("select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm')"))
print(meta['counts'],meta['settings'],meta['visibility'],meta['store_bytes'],flush=True)
sql('checkpoint')
sql("""load '$libdir/prior'; set prior.enable_vm=on;
create function pgadj.prior_bfs(text,bigint,int,text,int) returns table(neighbor bigint,distance int)
as '$libdir/prior','pgadj_bfs' language c volatile;
create function pgadj.prior_scan() returns jsonb as '$libdir/prior','pgadj_last_scan' language c volatile;
create function pgadj.prior_bfs_vertex(text,bigint,int,text,int,text,bigint,text)
 returns table(neighbor bigint,distance int,vertex_value bigint) as '$libdir/prior','pgadj_bfs_value' language c volatile;
create function pgadj.prior_bfs_text(text,bigint,int,text,int,text,text,text)
 returns table(neighbor bigint,distance int,value1 text,value2 text) as '$libdir/prior','pgadj_bfs' language c volatile;
create function pgadj.prior_bfs_candidates(text,bigint,int,text,int,bigint[],int)
 returns table(neighbor bigint,distance int) as '$libdir/prior','pgadj_bfs_candidates' language c volatile;
create function pgadj.prior_expand_project(text,bigint[],text,int[],boolean,text,text,text,text)
 returns table(source_vid bigint,neighbor bigint,eid bigint,type_id int,edge_value bigint,
 vertex_value bigint,value1 text,value2 text) as '$libdir/prior','pgadj_expand_project' language c volatile;
set default_transaction_read_only=on""")
assert val("show prior.enable_vm")=='on' and val("show transaction_read_only")=='on'
import queries
prior=load('../g6/results/times.json')
for key in ('counts','settings','visibility','store_bytes'):
    assert json.loads(json.dumps(meta[key]))==prior['meta'][key]
q=queries.suites()
isolated=sys.argv[1]=='ic1'
if isolated:
    q={'IC1':{k:q['IC1'][k] for k in ['g6','g7']}}
meta['queries']=q
for a,plans in q.items():
    assert plans['g7']==prior['meta']['queries'][a]['auto']
    for arm,text in plans.items():
        sql(f'prepare q_{a}_{arm} as '+text)
def query(a,arm,i,profile=False):
    params=pgquery.vals(a,cases[a][i]['args'])
    cmd=f'execute q_{a}_{arm}('+','.join(['%s']*len(params))+')'
    if profile:cmd='explain (analyze,buffers,format json,timing off) '+cmd
    return sql(cmd,params)
for a in q:
    for i in range(len(cases[a])):
        for arm in q[a]:
            validate(a,i,query(a,arm,i))
    print(a,'checked all inputs and variants')
data=dict(meta=meta,affinity=sorted(os.sched_getaffinity(0)),begin=state(),rounds=[])
for key in ('cpu.max','memory.max'):assert data['begin'][key]==prior['begin'][key]
for phase,num in [('warm',12),('main',160 if isolated else 40)]:
    for rep in range(num):
        rng=random.Random((71903 if isolated else 9747)+rep//2+(1800 if phase=='main' else 0))
        order=[(a,i) for a in q for i in range(len(cases[a]))]
        rng.shuffle(order)
        obs=[]
        for a,i in order:
            arms=list(q[a]);rng.shuffle(arms)
            if rep%2:arms.reverse()
            for arm in arms:
                t=time.perf_counter_ns()
                result=query(a,arm,i)
                dt=time.perf_counter_ns()-t
                h=validate(a,i,result)
                obs.append([a,i,arm,dt,h])
                del result
        data['rounds'].append(dict(phase=phase,rep=rep,obs=obs))
        if rep%4==3:
            print(phase,rep+1,{k:round(statistics.mean(t for a,i,b,t,h in obs if a=='IC1' and k==b)/1e6,2) for k in q['IC1']})
data['end']=state()
assert data['begin']['memory.events']==data['end']['memory.events']
if isolated:
    save('results/ic1.json',data)
    db.close()
    sys.exit(0)
save('results/times.json',data)
def walk(p):
    yield p
    for x in p.get('Plans',[]):yield from walk(x)
probes={};plans={}
for a in q:
    probes[a]={};plans[a]={}
    for arm in q[a]:
        probes[a][arm]=[];plans[a][arm]=[]
        for i in range(len(cases[a])):
            pl=query(a,arm,i,True)[0][0][0]
            s=val('select pgadj.'+('prior_scan' if arm=='g6' else 'last_scan')+'()')
            tree=list(walk(pl['Plan']))
            vid=sum(x['Actual Loops'] for x in tree if x.get('Index Name')=='vertex_pkey')
            calls=sum(x['Actual Loops'] for x in tree if x['Node Type']=='Function Scan')
            assert pl['Plan']['Actual Rows']==cases[a][i]['rows']
            probes[a][arm].append(dict(last=s,vid_probes=vid,calls=calls,hits=pl['Plan']['Shared Hit Blocks'],reads=pl['Plan']['Shared Read Blocks']))
            plans[a][arm].append(pl)
    print(a,'plans collected')
save('results/counters.json',probes)
save('results/plans.json',plans)
# Isolate the search portion under identical parameter bindings, outside timing.
stages={}
for a in ['IC1','IC11']:
    stages[a]={}
    for arm in q[a]:
        if a=='IC1':
            stmt=queries.query(a,arm,stage='bfs')
            typ='bigint,text'
        else:
            stmt=queries.query(a,arm).split('select j.id,j.firstname')[0]+' select * from friends'
            typ='bigint,text,integer'
        tag=f'part_{a}_{arm}'
        sql(f'prepare {tag}({typ}) as '+stmt)
        stages[a][arm]=[]
        for i,case in enumerate(cases[a]):
            params=pgquery.vals(a,case['args'])
            res=sql('execute '+tag+'('+','.join(['%s']*len(params))+')',params)
            s=val('select pgadj.'+('prior_scan' if arm=='g6' else 'last_scan')+'()')
            assert s['method']=='bfs_candidates' and len(res)==s['rows']
            s['digest']=digest(sorted(res))
            if arm!='g6':
                assert s['digest']==stages[a]['g6'][i]['digest']
            stages[a][arm].append(s)
save('results/stages.json',stages)
print('stage verification complete')
db.close()
