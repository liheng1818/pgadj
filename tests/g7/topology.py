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
m=int(sys.argv[1]);assert m in (0,1)
g=load(f'../g1/results/input{m}.json')
work=load('../g1/results/work.json')
sql("""create extension pgadj; create extension pg_visibility;set pgadj.enable_vm=on;
    set work_mem='8MB'; set maintenance_work_mem='32MB'; set statement_timeout='180s';
    set max_parallel_workers_per_gather=0;
    create table vertex(vid bigint primary key,label_id int not null,personId bigint,firstName text,lastName text,
      gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text)
      with(autovacuum_enabled=false);
    create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
      creationDate bigint) with(autovacuum_enabled=false);
    load '$libdir/prior'; set prior.enable_vm=on;
    create function pgadj.prior_bfs(text,bigint,int,text,int) returns table(neighbor bigint,distance int)
       as '$libdir/prior','pgadj_bfs' language c volatile;""")
for h in ('vertex','edge'):
    f=Path(os.environ.get('G4_INPUT','../g4/build'))/f'{m}.{h[0]}'
    assert sha(f.read_bytes())==g['files'][f.name]
    with f.open() as fp,db.cursor() as c:c.copy_from(fp,h)
    sql('vacuum (freeze,analyze,disable_page_skipping) '+h)
    assert not val(f"select count(*) from {h} h join pg_visibility_map('{h}') m on (h.ctid::text::point)[0]::int8=m.blkno where not m.all_visible")
meta=val("select pgadj.create_graph_index('social','vertex','edge','C32',1,'creationdate','creationdate')")
assert meta['coverage'] and meta['vertex_coverage']
sql('checkpoint')
sql('set default_transaction_read_only=on')
refs=[];queries=[]
assert len(work)==25
extra=int(os.environ.get('G7_REPEAT',0))
assert extra in (0,1,2,3)
if extra:
    kinds=(('G1','G2','G4') if m==0 else ('G1',)) if extra==3 else ('G2',)
    work=[x for x in work if x['query'] in kinds]
    assert len(work)==5*len(kinds)
for x in work:
    names=['pgadj.prior_bfs','pgadj.bfs']
    fns=[f"""{fn}('social',{x['vid']},{x['depth']},'{x['dir']}',1)""" for fn in names]
    a,b=[sql('select * from '+fn) for fn in fns]
    assert a==b and sha(str(sorted(a)).encode())==x['answer']
    s=val('select pgadj.last_scan()')
    assert s['vertex_heap']==s['edge_heap']==0 and s['vertex_vm']==len(a)+1
    refs.append([(len(a),sum(k for k,d in a),sum(d for k,d in a))])
    queries.append(['select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from '+fn for fn in fns])
out=dict(meta=meta,begin=state(),graph=m,queries=queries,rounds=[])
for phase,n in [('warm',12 if extra else 8),('main',320 if extra==3 else 640 if extra==2 else 160 if extra else 48)]:
    for rep in range(n):
        rng=random.Random((91265 if extra==3 else 5734 if extra==2 else 17923 if extra else 9209)+rep//2+(100 if phase=='main' else 0))
        seq=list(range(len(work)));rng.shuffle(seq);obs=[]
        for i in seq:
            order=[0,1];rng.shuffle(order)
            if rep%2:order.reverse()
            for k in order:
                t=time.perf_counter_ns()
                result=sql(queries[i][k])
                dt=time.perf_counter_ns()-t
                assert result==refs[i]
                obs.append([i,k,dt])
        out['rounds'].append(dict(phase=phase,rep=rep,obs=obs))
        if rep%8==7:print('G1-G5',m,phase,rep+1)
out['end']=state()
assert out['begin']['memory.events']==out['end']['memory.events']
save(f'results/confirm{m}.json' if extra==3 else 'results/long1.json' if extra==2 else f'results/repeat{m}.json' if extra else f'results/topo{m}.json',out)
db.close()
