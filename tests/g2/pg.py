import os,sys,json,random,statistics,time,hashlib,platform
from pathlib import Path
m=int(sys.argv[1]);assert m in (0,1) and __debug__
def load(f):return json.loads(Path(f).read_text())
graph=load(f'../g1/results/input{m}.json')
work=load('../g1/results/work.json')
assert len(work)==25
def digest(obj):return hashlib.sha256(str(obj).encode()).hexdigest()
def save(f,obj):
    dest=Path(f);tmp=dest.with_suffix('.tmp')
    tmp.write_text(json.dumps(obj,ensure_ascii=False,separators=(',',':'),default=str))
    tmp.replace(dest)
def states():
    return {k:Path('/sys/fs/cgroup/'+k).read_text().strip() for k in ('cpu.max','memory.max','cpu.stat','memory.events','memory.current')}
arms=['T','V','N','E','VE']
import psycopg2
db=psycopg2.connect(host='127.0.0.1',port=os.environ['PGPORT'],dbname="postgres",connect_timeout=8,sslmode='disable')
db.autocommit=True
cur=db.cursor()
def rows(q):
    cur.execute(q)
    return cur.fetchall() if cur.description else []
def val(q):return rows(q)[0][0]
assert Path(val("show data_directory"))==Path(os.environ["PGDATA"])==Path(os.environ['PGHOST'])/'data'
assert Path(os.environ['PGHOST']).parent==Path.cwd()/'build'
assert val('show listen_addresses')=='127.0.0.1'
rows("""create extension pgadj;create extension pg_visibility;
set pgadj.enable_vm=on;
set work_mem='8MB';set max_parallel_workers_per_gather=0;
set maintenance_work_mem='32MB';set statement_timeout='180s';
create function pgadj.next_probe(text,bigint,int,text,int,text,boolean)
returns table(k bigint,v bigint) as '$libdir/pgadj','g1_bfs' language c strict volatile;
revoke all on function pgadj.next_probe(text,bigint,int,text,int,text,boolean) from public;
create table vertex(vid bigint primary key,label_id int not null,personId bigint,firstName text,lastName text,
gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text)
with(autovacuum_enabled=false);
create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
creationDate bigint) with(autovacuum_enabled=false);""")
meta={'driver':psycopg2.__version__,'coverage':{},'checks':[]}
rows("""load '$libdir/g1base'; set g1base.enable_vm=on;
create function pgadj.base_probe(text,bigint,int,text,int,text,boolean)
returns table(k bigint,v bigint) as '$libdir/g1base','g1_bfs' language c strict volatile;
revoke all on function pgadj.base_probe(text,bigint,int,text,int,text,boolean) from public;
create table vertex0(like vertex including all) with (autovacuum_enabled=false);
create table edge0(like edge including all) with (autovacuum_enabled=false);
""")
for h in ['vertex0','edge0','vertex','edge']:
    file=Path(f'build/{m}.{h[0]}')
    assert hashlib.sha256(file.read_bytes()).hexdigest()==graph['files'][file.name]
    with open(file) as f:cur.copy_from(f,h)
    rows('vacuum (freeze,analyze,disable_page_skipping) '+h)
    tally=rows(f"""select count(distinct blkno),count(*) filter(where m.all_visible is not true),count(*)
            from {h} h left join pg_visibility_map('{h}') m on (h.ctid::text::point)[0]::int8=m.blkno""")[0]
    assert tally[1]==0 and tally[2]==graph['nodes' if h[0]=='v' else 'edges']
    meta['coverage'][h]=tally
    print(h,tally,flush=True)
rows("select pgadj.create_graph_index('base','vertex0','edge0','C32')")
rows('checkpoint')
status=val("select pgadj.create_graph_index('social','vertex','edge','C32',1,'creationdate')")
assert status['coverage'] and status['cover_type']==1
meta['store_bytes']={k:v for k,*v in rows('select name,pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry')}
assert meta['store_bytes']['base']==load(f'../g1/results/pg{m}.json')['config']['store_bytes']
meta['settings']=dict(rows("select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm','g1base.enable_vm')"))
meta['values']=list(map(int,rows('select count(*),sum(creationdate),sum(length(firstname)) from vertex where label_id=1')[0]+rows('select count(*),sum(creationdate) from edge where type_id=1')[0]))
assert meta['values']==load(f'../g1/results/neo{m}.json')['config']['values']
rows('checkpoint');print(meta,flush=True)
assert meta['settings']['pgadj.enable_vm']=='on' and meta['settings']['shared_buffers']=='16384'
assert os.sched_getaffinity(db.get_backend_pid())=={0,1}
fields='ns reached expanded examined reads vcount ecount vsum esum vvm evm batched leaves'.split()
def args(x):return f"'social',{x['vid']},{x['depth']},'{x['dir']}',1"
def probe(i,a,tag,check=False):
    arg=args(work[i])
    if tag=='base':arg=arg.replace("'social'","'base'")
    return f"select * from pgadj.{tag}_probe({arg},'{a}',{check})"
def sample(i,a,tag):
    q=probe(i,a,tag)
    start=time.perf_counter_ns()
    data=rows(q)
    elapsed=time.perf_counter_ns()-start
    assert [k for k,v in data]==list(range(len(fields)))
    return dict(zip(fields,[v for k,v in data]),e2e=elapsed)
def verify(i,a,tag,r):
    x=work[i]
    assert [r[k] for k in ('reached','expanded','examined')]==[x[k] for k in ('reached','expanded','examined')]
    assert r['vsum']==(x['nsum'] if a=='N' else x['vsum'] if 'V' in a else 0)
    assert r['esum']==(x['esum'] if 'E' in a else 0)
    vc=x['reached'] if a in ('V','VE','N') else 0
    ec=x['examined'] if 'E' in a and tag=='base' else 0
    assert (r['vcount'],r['ecount'],r['vvm'],r['evm'])==(vc,ec,x['reached']+1-vc,x['examined']-ec),(r,i,a,tag)
    assert 0<r['ns']<=r['e2e']
tags=['base','next']
for i,x in enumerate(work):
    ids=rows('select * from pgadj.bfs('+args(x)+')')
    assert digest(sorted(ids))==x['answer']
    assert ids==rows(probe(i,'VE','next',True))==rows(probe(i,'VE','base',True))
    assert ids==rows('select * from pgadj.bfs_min('+args(x)+',0)')
    st=val('select pgadj.last_scan()')
    assert st['edge_heap']==0 and st['edge_vm']==x['examined']
    for tag in tags:
        for a in arms:verify(i,a,tag,sample(i,a,tag))
    meta['checks'].append(x['answer'])
rows('set pgadj.enable_vm=off')
r=sample(6,'VE','next')
assert r['ecount']==work[6]['examined'] and r['esum']==work[6]['esum']
assert sample(6,'T','base')['ecount']==0
rows('set pgadj.enable_vm=on')
print('PASS 250 arms, full ID/distance sets, inclusive BFS and VM isolation')
def idx():
    rows('select pg_stat_force_next_flush()');rows('select pg_stat_clear_snapshot()')
    return dict(rows("select indexrelname,idx_scan from pg_stat_user_indexes where indexrelname in ('edge_pkey','vertex_pkey','edge0_pkey','vertex0_pkey')"))
if os.getenv('G2_TOPOLOGY')=='1':
    import topology
    topology.run(m,work,rows,args,digest,meta,states,save,idx)
    db.close()
    sys.exit(0)
before=idx()
assert os.sched_getaffinity(0)=={0,1}
runs=dict(config=meta,begin=states(),rounds=[])
fname=f'results/pg{m}.json'
for phase,n in [('warm',12),('main',16)]:
    for rep in range(n):
        rr=[]
        rng=random.Random(10951+rep+1000*(phase=='warm'))
        order=list(range(25));rng.shuffle(order)
        for i in order:
            seq=arms[:];rng.shuffle(seq)
            for a in seq:
                pair={}
                for tag in (tags if (i+rep+arms.index(a))%2==0 else tags[::-1]):
                    v=sample(i,a,tag)
                    verify(i,a,tag,v)
                    pair[tag]=v
                rr.append(dict(i=i,arm=a,**pair))
        runs['rounds'].append(dict(phase=phase,rep=rep,rows=rr))
        print(m,phase,rep+1,[round(sum(z[k]['ns'] for z in rr)/1e6) for k in tags],
            'reads',sum(z[k]['reads'] for z in rr for k in tags),flush=True)
        if (rep+1)%4==0:save(fname,runs)
after=idx()
assert before==after and len(after)==4
runs.update(idx=[before,after],end=states())
save(fname,runs)
db.close()
