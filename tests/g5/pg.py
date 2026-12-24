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
set default_transaction_read_only=on""")
assert val("show prior.enable_vm")=='on' and val("show transaction_read_only")=='on'
prior=load('../ldbcprops/results/pair.json')
for key in ('counts','settings','visibility','store_bytes'):
    assert json.loads(json.dumps(meta[key]))==prior['meta'][key],(key,meta[key],prior['meta'][key])
b=pgquery.templates()['B']
bn=point.point('BN')
assert b==prior['meta']['queries']['B'] and bn==prior['queries']['BN']
assert len(cases['B'])==len(cases['BN'])==16
assert all(x['args']==y['args'] for x,y in zip(cases['B'],cases['BN']))
q={'g4':b.replace('pgadj.bfs(','pgadj.prior_bfs('),'b':b,
   'g4pk':bn.replace('pgadj.bfs(','pgadj.prior_bfs('),'pk':bn}
full={'pk':"select b.neighbor,b.distance,f.firstname,f.lastname from "+bn.split(' from ',1)[1]}
for mode in ('direct','batch'):
    fn=f"pgadj.bfs_text('social',(select vid from vertex where label_id=1 and id=$1),2,'BOTH',1,'firstname','lastname','{mode}')"
    q[mode]=f"select count(*),coalesce(sum(length(f.value1)+length(f.value2)),0) from {fn} f"
    full[mode]='select * from '+fn
queries={**q,**{'raw_'+k:v for k,v in full.items()}}
meta['queries']=queries
for a,t in queries.items():sql('prepare q_'+a+' as '+t)
def query(a,i,profile=False):
    params=pgquery.vals('BN',cases['BN'][i]['args'])
    cmd='execute q_'+a+'(%s)'
    if profile:cmd='explain (analyze,buffers,format json,timing off) '+cmd
    return sql(cmd,params)
refs=[]
for i in range(16):
    out=query('raw_pk',i)
    assert len(out)==cases['BN'][i]['sum'][0]
    assert len(set(x[0] for x in out))==len(out)
    assert all(out==query('raw_'+m,i) for m in ('direct','batch'))
    for a in q: validate('B' if a in ('b','g4') else 'BN',i,query(a,i))
    refs.append(out)
meta['checks']=[dict(rows=len(r),hash=digest(r)) for r in refs]
print('full FIFO, raw names and aggregate hashes checked',sum(map(len,refs)))
data=dict(meta=meta,affinity=sorted(os.sched_getaffinity(0)),begin=state(),rounds=[])
for key in ('cpu.max','memory.max'):assert data['begin'][key]==prior['begin'][key]
for group,arms,warm,main in [('agg',list(q),12,32),('raw',['raw_'+k for k in full],6,16)]:
    for phase,num in [('warm',warm),('main',main)]:
        for rep in range(num):
            rng=random.Random(45277+rep//2+(1000 if phase=='main' else 0))
            order=list(range(16));rng.shuffle(order)
            obs=[]
            for i in order:
                armorder=arms[:];rng.shuffle(armorder)
                if rep%2:armorder.reverse()
                for a in armorder:
                    t=time.perf_counter_ns()
                    result=query(a,i)
                    dt=time.perf_counter_ns()-t
                    if group=='agg':
                        h=validate('B' if a in ('b','g4') else 'BN',i,result)
                    else:
                        assert result==refs[i]
                        h=meta['checks'][i]['hash']
                    obs.append([a,i,dt,h])
                    del result
            data['rounds'].append(dict(group=group,phase=phase,rep=rep,obs=obs))
            if rep%4==3 or rep+1==num:
                print(group,phase,rep+1,{a:round(statistics.mean(t for k,i,t,h in obs if k==a)/1e6,3) for a in arms})
data['end']=state()
assert data['begin']['memory.events']==data['end']['memory.events']
save('results/times.json',data)
def walk(p):
    yield p
    for x in p.get('Plans',[]):yield from walk(x)
probes={};plans={}
for a in q:
    plans[a]=[];probes[a]=[]
    for i in range(16):
        pl=query(a,i,True)[0][0][0]
        s=val('select pgadj.'+('prior_scan' if a.startswith('g4') else 'last_scan')+'()')
        tree=list(walk(pl['Plan']))
        n=len(refs[i])
        p=sum(x['Actual Loops'] for x in tree if x.get('Index Name')=='vertex_pkey')
        assert p==(n if a.endswith('pk') else 0)
        assert s['rows']==n and s['vertex_heap']==(n if a in ('direct','batch') else 0)
        assert s['edge_heap']==0 and not s['result_spilled']
        if a in ('direct','batch'):
            assert s['vertex_text_rows']==n and (a!='batch' or s['heap_groups']>0)
            assert [(k,d,aa,bb) for k,d,aa,bb in query('raw_'+a,i)]==refs[i]
        if a=='batch':
            # Count physical blocks per batched layer from the heap itself.
            act=sql("""select b.distance,count(*),count(distinct (v.ctid::text::point)[0])
                      from pgadj.bfs('social',(select vid from vertex where label_id=1 and id=%s),2,'BOTH',1) b
                      join vertex v on v.vid=b.neighbor group by b.distance order by 1""",
                      (cases['BN'][i]['args']['personId'],))
            assert sum(x[2] for x in act if x[0]==2 or s['route_rows'])==s['heap_groups']
            s['physical_by_layer']=act
        probes[a].append(dict(stats=s,vid_probes=p,hits=pl['Plan']['Shared Hit Blocks'],reads=pl['Plan']['Shared Read Blocks']))
        plans[a].append(pl)
save('results/counters.json',probes)
save('results/plans.json',plans)
print('all physical counters checked')
db.close()
