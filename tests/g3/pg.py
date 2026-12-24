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
# G2 has its own backend and AM. After the G2 comparison its database
# is dropped. Both compact readers and G3 then use one shared PG backend
# to remove CPU placement and backend scheduling as confounders.
dbs={'g3':primary}
def build(k):
    if k=='g2':
        sql(primary,'create database '+k)
        dbs[k]=connect(k)
    if k=='compact':
        dbs[k]=primary
        sql(primary,'create table vertex0(like vertex, primary key(vid)) with(autovacuum_enabled=false);create table edge0(like edge, primary key(eid)) with(autovacuum_enabled=false)')
    db=dbs[k]
    ext,lib=('prior','g2base') if k=='g2' else ('pgadj','pgadj')
    if k!='compact':
        sql(db,f"""create extension {ext}; create extension pg_visibility;set pgadj.enable_vm=on;
    set work_mem='8MB'; set maintenance_work_mem='32MB'; set statement_timeout='180s';
    set max_parallel_workers_per_gather=0;
    create function pgadj.test_probe(text,bigint,int,text,int,text,boolean)
      returns table(k bigint,v bigint) as '$libdir/{lib}','g1_bfs' language c strict volatile;
    revoke all on function pgadj.test_probe(text,bigint,int,text,int,text,boolean) from public;
    create table vertex(vid bigint primary key,label_id int not null,personId bigint,firstName text,lastName text,
      gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text)
      with(autovacuum_enabled=false);
    create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
      creationDate bigint) with(autovacuum_enabled=false);""")
    if k=='compact':
        sql(db,"""load '$libdir/g1base';set g1base.enable_vm=on;
        create function pgadj.g1_probe(text,bigint,int,text,int,text,boolean)
          returns table(k bigint,v bigint) as '$libdir/g1base','g1_bfs' language c strict volatile;
        create function pgadj.g1_bfs(text,bigint,int,text,int) returns table(neighbor bigint,distance int)
          as '$libdir/g1base','pgadj_bfs' language c volatile;
        revoke all on all functions in schema pgadj from public;""")
        dbs['g1']=db
    info=dict(heap={})
    suffix='0' if k=='compact' else ''
    graph_name='base' if k=='compact' else 'social'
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
    extra='' if k=='compact' else ",1,'creationdate'"
    status=val(db,f"select pgadj.create_graph_index('{graph_name}','vertex{suffix}','edge{suffix}','C32'"+extra+")")
    assert status['coverage']==(k!='compact')
    info['store_bytes']=sql(db,'select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry where name=\'%s\''%graph_name)[0]
    if k!='g3':
        assert list(info['store_bytes'])==load(f'../g2/results/pg{m}.json')['config']['store_bytes']['social' if k=='g2' else 'base']
    info['settings']=dict(sql(db,"select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm')"))
    info['values']=list(map(int,sql(db,'select count(*),sum(creationdate),sum(length(firstname)) from vertex%s where label_id=1'%suffix)[0]+sql(db,'select count(*),sum(creationdate) from edge%s where type_id=1'%suffix)[0]))
    assert info['values']==load(f'../g1/results/neo{m}.json')['config']['values']
    assert info['settings']['shared_buffers']=='16384' and info['settings']['pgadj.enable_vm']=='on'
    sql(db,'checkpoint')
    meta['branches'][k]=info
    print(m,k,info)
def args(i,k='g3'):
    x=work[i]
    name='base' if k in ('compact','g1') else 'social'
    return f"'{name}',{x['vid']},{x['depth']},'{x['dir']}',1"
def call(i,k):return f"pgadj.{'g1_bfs' if k=='g1' else 'bfs'}({args(i,k)})"
def probe(i,k,a,check=False):
    return f"select * from pgadj.{'g1_probe' if k=='g1' else 'test_probe'}({args(i,k)},'{a}',{check})"
fields='ns reached expanded examined reads vcount ecount vsum esum vvm evm batched leaves'.split()
refs={}
def sample(i,k,a):
    c=dbs[k];x=work[i]
    if a=='SQL':
        q='select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from '+call(i,k)
    else:q=probe(i,k,a)
    start=time.perf_counter_ns()
    res=sql(c,q)
    total=time.perf_counter_ns()-start
    if a=='SQL':
        assert res==[refs[i]]
        return dict(e2e=total)
    assert [z[0] for z in res]==list(range(len(fields)))
    r=dict(zip(fields,[z[1] for z in res]),e2e=total)
    assert 0<r['ns']<=total and all(r[t]==x[t] for t in ('reached','expanded','examined'))
    assert r['esum']==(x['esum'] if 'E' in a else 0)
    assert r['vsum']==(x['nsum'] if a=='N' else x['vsum'] if 'V' in a else 0)
    vc=x['reached'] if a in ('V','VE','N') else 0
    ec=x['examined'] if k=='g1' and 'E' in a else 0
    assert (r['vcount'],r['ecount'],r['vvm'],r['evm'])==(vc,ec,x['reached']+1-vc,x['examined']-ec)
    return r
def check(k):
    c=dbs[k]
    meta['checks'][k]=[]
    for i,x in enumerate(work):
        ans=sql(c,'select * from '+call(i,k))
        assert digest(sorted(ans))==x['answer']
        ref=(len(ans),sum(a for a,b in ans),sum(b for a,b in ans))
        assert refs.setdefault(i,ref)==ref
        if k in ('g2','g3'):
            st=val(c,'select pgadj.last_scan()')
            if k=='g3':
                assert st['property_decodes']==0 and st['edge_heap']==0
                meta.setdefault('direct',[]).append(st['direct_keys'])
                meta.setdefault('topology',[]).append([st['packed_keys'],st['leaves'],st['edge_vm']])
            assert ans==sql(c,'select * from pgadj.bfs_min('+args(i)+',0)')
            st=val(c,'select pgadj.last_scan()')
            assert st['edge_heap']==0 and st['edge_vm']==x['examined']
            if k=='g3':
                assert st['property_decodes']==x['examined'] and st['direct_keys']==0
                meta.setdefault('property',[]).append([st['packed_keys'],st['leaves'],st['property_decodes']])
        assert ans==sql(c,probe(i,k,'VE' if k!='compact' else 'T',True))
        meta['checks'][k].append(x['answer'])
    print(m,k,'PASS 25 ID and distance sets')
def idx(c):
    sql(c,'select pg_stat_force_next_flush()');sql(c,'select pg_stat_clear_snapshot()')
    return dict(sql(c,"select indexrelname,idx_scan from pg_stat_user_indexes where indexrelname in ('vertex_pkey','edge_pkey','vertex0_pkey','edge0_pkey')"))
runs=dict(config=meta,begin=states(),rounds=[],counters={})
def measure(kind,strategies):
    curs=sorted(set(k for a,keys in strategies for k in keys if k!='g1'))
    before={k:idx(dbs[k]) for k in curs}
    for phase,n in [('warm',12),('main',16)]:
        for rep in range(n):
            rng=random.Random(10951+rep+1000*(phase=='warm'))
            order=list(range(25));rng.shuffle(order)
            rr=[]
            for i in order:
                seq=list(range(len(strategies)));rng.shuffle(seq)
                for j in seq:
                    a,keys=strategies[j]
                    repeat=3 if kind=='control' and a in ('T','SQL') else 1
                    for z in range(repeat):
                        p=(i+rep+j+z)%len(keys)
                        order2=keys[p:]+keys[:p]
                        if len(keys)>2 and (i+rep+j)%2:order2=order2[::-1]
                        rr.append(dict(i=i,arm=a,sub=z,obs={k:sample(i,k,a) for k in order2}))
            runs['rounds'].append(dict(kind=kind,phase=phase,rep=rep,rows=rr))
            print(m,kind,phase,rep+1,'misses',sum(v.get('reads',0) for d in rr for v in d['obs'].values()),
                'T ms',[round(sum(d['obs'][k]['ns'] for d in rr if d['arm']=='T' and d['sub']==0)/1e6) for k in strategies[0][1]])
            if (rep+1)%4==0:save(f'build/checkpoint{m}.json',runs)
    after={k:idx(dbs[k]) for k in curs}
    assert before==after and all(len(v)==(4 if kind=='control' else 2) for v in after.values())
    runs['counters'][kind]=[before,after]
build('g3');build('g2');check('g3');check('g2')
measure('paired',[(a,['g2','g3']) for a in arms+['SQL']])
dbs['g2'].close()
sql(primary,'drop database g2');sql(primary,'checkpoint')
build('compact');check('compact');check('g1')
measure('control',[('T',['g1','compact','g3']),('SQL',['g1','compact','g3']),('E',['g1','g3'])])
runs['end']=states()
save(f'results/pg{m}.json',runs)
primary.close()
