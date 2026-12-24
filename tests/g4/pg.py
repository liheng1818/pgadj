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
def connect(name):
    c=psycopg2.connect(host='127.0.0.1',port=os.environ['PGPORT'],dbname=name,connect_timeout=8,sslmode='disable')
    c.autocommit=True
    assert os.sched_getaffinity(c.get_backend_pid())=={0,1}
    return c
def sql(c,q):
    with c.cursor() as cur:
        cur.execute(q)
        return cur.fetchall() if cur.description else []
def val(c,q):return sql(c,q)[0][0]
assert os.sched_getaffinity(0)=={0,1}
primary=connect('postgres')
assert Path(val(primary,'show data_directory'))==Path(os.environ['PGDATA'])==Path(os.environ['PGHOST'])/'data'
assert Path(os.environ['PGHOST']).parent==Path.cwd()/'build'
assert val(primary,'show listen_addresses')=='127.0.0.1'
meta=dict(graph=graph,driver=psycopg2.__version__,checks={},branches={})
dbs={'g4':primary,'off':primary,'g3':primary}
# One backend, two physical builds, three readers. G3 reads the original
# unmodified G3 page format of the edge-only build via the prior DSO.
def build(k):
    if k=='off':
        sql(primary,'create table vertex0(like vertex, primary key(vid)) with(autovacuum_enabled=false);create table edge0(like edge, primary key(eid)) with(autovacuum_enabled=false)')
    db=primary
    if k=='init':
        sql(db,"""create extension pgadj; create extension pg_visibility;set pgadj.enable_vm=on;
    set work_mem='8MB'; set maintenance_work_mem='32MB'; set statement_timeout='180s';
    set max_parallel_workers_per_gather=0;
    create function pgadj.test_probe(text,bigint,int,text,int,text,boolean)
      returns table(k bigint,v bigint) as '$libdir/pgadj','test_bfs' language c strict volatile;
    revoke all on function pgadj.test_probe(text,bigint,int,text,int,text,boolean) from public;
    create table vertex(vid bigint primary key,label_id int not null,personId bigint,firstName text,lastName text,
      gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text)
      with(autovacuum_enabled=false);
    create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
      creationDate bigint) with(autovacuum_enabled=false);""")
        sql(db,"""load '$libdir/prior';set prior.enable_vm=on;
        create function pgadj.prior_probe(text,bigint,int,text,int,text,boolean)
          returns table(k bigint,v bigint) as '$libdir/prior','test_bfs' language c strict volatile;
        create function pgadj.prior_bfs(text,bigint,int,text,int) returns table(neighbor bigint,distance int)
          as '$libdir/prior','pgadj_bfs' language c volatile;
        revoke all on all functions in schema pgadj from public;""")
        return
    info=dict(heap={})
    suffix='0' if k=='off' else ''
    graph_name='base' if k=='off' else 'social'
    for h in ['vertex'+suffix,'edge'+suffix]:
        file=Path(f'build/{m}.{h[0]}')
        assert hashlib.sha256(file.read_bytes()).hexdigest()==graph['files'][file.name]
        with file.open() as f,db.cursor() as cur:cur.copy_from(f,h)
        sql(db,'vacuum (freeze,analyze,disable_page_skipping) '+h)
        tally=sql(db,f"""select count(*),count(*) filter(where m.all_visible is not true),count(distinct blkno)
            from {h} h left join pg_visibility_map('{h}') m on (h.ctid::text::point)[0]::int8=m.blkno""")[0]
        assert tally[1]==0 and tally[0]==graph['nodes' if h.startswith('vertex') else 'edges']
        info['heap'][h]=tally
    sql(db,'checkpoint')
    extra=",1,'creationdate'" if k=='off' else ",1,'creationdate','creationdate'"
    status=val(db,f"select pgadj.create_graph_index('{graph_name}','vertex{suffix}','edge{suffix}','C32'"+extra+")")
    assert status['coverage'] and status['vertex_coverage']==(k=='g4')
    info['store_bytes']=sql(db,'select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry where name=\'%s\''%graph_name)[0]
    old=load(f'../g3/results/pg{m}.json')['config']['branches']['g3']
    assert list(info['store_bytes'])==old['store_bytes']
    info['settings']=dict(sql(db,"select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm')"))
    info['values']=list(map(int,sql(db,'select count(*),sum(creationdate),sum(length(firstname)) from vertex%s where label_id=1'%suffix)[0]+sql(db,'select count(*),sum(creationdate) from edge%s where type_id=1'%suffix)[0]))
    assert info['values']==load(f'../g1/results/neo{m}.json')['config']['values']
    assert info['settings']['shared_buffers']=='16384' and info['settings']['pgadj.enable_vm']=='on'
    sql(db,'checkpoint')
    assert info['settings']==old['settings'] and val(db,'show prior.enable_vm')=='on'
    meta['branches'][k]=info
    print(m,k,info)
def args(i,k):
    x=work[i]
    return f"""'{"social" if k=="g4" else "base"}',{x['vid']},{x['depth']},'{x['dir']}',1"""
def bfs(i,k):return f"pgadj.{'prior_bfs' if k=='g3' else 'bfs'}({args(i,k)})"
def vertex(i,k):return f"pgadj.bfs_vertex({args(i,k)},'creationdate')"
def probe(i,k,a,check=False):
    return f"select * from pgadj.{'prior_probe' if k=='g3' else 'test_probe'}({args(i,k)},'{a}',{check})"
fields='ns reached expanded examined reads vcount ecount vsum esum vvm evm batched leaves inline inits'.split()
refs={}
def sample(i,k,a):
    x=work[i]
    if a=='SQL':q='select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from '+bfs(i,k)
    elif a=='P':q='select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0),coalesce(sum(vertex_value),0)::bigint from '+vertex(i,k)
    else:q=probe(i,k,a)
    start=time.perf_counter_ns()
    res=sql(primary,q)
    total=time.perf_counter_ns()-start
    if a in ('SQL','P'):
        assert res==[refs[i]+((x['vsum'],) if a=='P' else ())]
        return dict(e2e=total)
    assert [z[0] for z in res]==list(range(len(fields)))
    r=dict(zip(fields,[z[1] for z in res]),e2e=total)
    assert 0<r['ns']<=total and all(r[t]==x[t] for t in ('reached','expanded','examined'))
    assert r['esum']==(x['esum'] if 'E' in a else 0)
    assert r['vsum']==(x['nsum'] if a=='N' else x['vsum'] if a in ('V','VE') else 0)
    hot=a in ('V','VE') and k=='g4'
    vc=x['reached']+1 if a=='TV' else x['reached'] if a=='N' or (a in ('V','VE') and not hot) else 0
    assert (r['vcount'],r['ecount'],r['vvm'],r['evm'])==(vc,0,x['reached']+1-vc,x['examined']),(k,a,r)
    assert r['inline']==(x['reached'] if hot else 0)
    assert r['inits']==int(k!='g3' and a!='N' and vc>0)
    return r
def check(k):
    meta['checks'][k]=[]
    for i,x in enumerate(work):
        ans=sql(primary,'select * from '+bfs(i,k))
        assert digest(sorted(ans))==x['answer']
        ref=(len(ans),sum(a for a,b in ans),sum(b for a,b in ans))
        assert refs.setdefault(i,ref)==ref
        if k!='g3':
            st=val(primary,'select pgadj.last_scan()')
            assert st['vertex_inline']==st['vertex_heap']==st['property_decodes']==st['edge_heap']==0
            prop=sql(primary,'select * from '+vertex(i,k))
            assert prop==[(a,b,stamps[a]) for a,b in ans]
            assert sum(t[2] for t in prop)==x['vsum']
            st=val(primary,'select pgadj.last_scan()')
            assert st['vertex_inline']==(len(ans) if k=='g4' else 0)
            assert st['vertex_heap']==(0 if k=='g4' else len(ans))
            assert st['edge_heap']==0 and st['edge_vm']==x['examined']
            meta.setdefault('stats',{}).setdefault(k,[]).append(st)
        assert ans==sql(primary,probe(i,k,'VE',True))
        meta['checks'][k].append(x['answer'])
        for a in arms+['TV']:sample(i,k,a)
    print(m,k,'PASS all outputs, VM and property sums')
def idx():
    sql(primary,'select pg_stat_force_next_flush()');sql(primary,'select pg_stat_clear_snapshot()')
    return dict(sql(primary,"select indexrelname,idx_scan from pg_stat_user_indexes where indexrelname in ('vertex_pkey','edge_pkey','vertex0_pkey','edge0_pkey')"))
reverse=os.environ.get('G4_REVERSE')=='1'
build('init')
for layout in (('off','g4') if reverse else ('g4','off')):build(layout)
target='results/reverse' if reverse else 'results'
scratch='rev' if reverse else 'checkpoint'
stamps=dict(sql(primary,'select vid,creationdate from vertex'))
for k in ['g3','g4','off']:check(k)
runs=dict(config=meta,begin=states(),rounds=[],before=idx(),affinity=sorted(os.sched_getaffinity(0)))
strategies={'T':['g3','g4','off'],'V':['g3','g4','off'],'VE':['g3','g4'],'N':['g3','g4'],'E':['g3','g4'],
            'TV':['g3','g4'],'SQL':['g3','g4','off'],'P':['off','g4']}
if reverse:strategies={a:strategies[a] for a in ['T','SQL','N']}
# Separate the G3 comparison and the off/on comparison. Each physical
# graph is read exactly twice per quartet, alternating the leading pair.
for a in ('T','SQL','V'):
    if a in strategies:strategies[a]=['g3','g4','off','cover']
for phase,n in [('warm',12),('main',16)]:
    for rep in range(n):
        rng=random.Random(10951+rep+1000*(phase=='warm'))
        order=list(range(25));rng.shuffle(order)
        rr=[]
        for i in order:
            seq=list(strategies);rng.shuffle(seq)
            for a in seq:
                keys=strategies[a][:]
                for sub in range(3 if a in ('T','SQL') else 1):
                    code=i+rep+sub+list(strategies).index(a)
                    order_now=keys[:]
                    if len(keys)==4 and code&2:order_now=keys[2:]+keys[:2]
                    if code&1:order_now.reverse()
                    rr.append(dict(i=i,arm=a,sub=sub,obs={k:sample(i,'g4' if k=='cover' else k,a) for k in order_now}))
        runs['rounds'].append(dict(phase=phase,rep=rep,rows=rr))
        print(m,phase,rep+1,'misses',sum(v.get('reads',0) for d in rr for v in d['obs'].values()),
              'T ms',[round(sum(d['obs'][k]['ns'] for d in rr if d['arm']=='T')/3e6) for k in strategies['T']])
        if (rep+1)%4==0 and rep<15:save(f'build/{scratch}{m}.json',runs)
runs['after']=idx()
assert len(runs['before'])==4 and runs['before']==runs['after']
runs['end']=states()
save(f'{target}/pg{m}.json',runs)
primary.close()
