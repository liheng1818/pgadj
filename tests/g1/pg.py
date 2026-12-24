from measure import *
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
create function pgadj.g1_bfs(text,bigint,int,text,int,text,boolean)
returns table(k bigint,v bigint) as '$libdir/pgadj','g1_bfs' language c strict volatile;
revoke all on function pgadj.g1_bfs(text,bigint,int,text,int,text,boolean) from public;
create table vertex(vid bigint primary key,label_id int not null,personId bigint,firstName text,lastName text,
gender text,birthday bigint,creationDate bigint,locationIP text,browserUsed text,speaks text,email text)
with(autovacuum_enabled=false);
create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
creationDate bigint) with(autovacuum_enabled=false);""")
meta={'driver':psycopg2.__version__,'coverage':{},'checks':[]}
for h in ['vertex','edge']:
    file=Path(f'build/{m}.{h[0]}')
    assert hashlib.sha256(file.read_bytes()).hexdigest()==graph['files'][file.name]
    with open(file) as f: cur.copy_from(f,h)
    for attempt in range(8):
        rows('vacuum (freeze,analyze,disable_page_skipping) '+h)
        tally=rows(f"select pg_relation_size('{h}')/8192,all_visible from pg_visibility_map_summary('{h}')")[0]
        full=rows(f"""select count(distinct blkno),count(*) filter(where m.all_visible is not true),
                    count(*) from {h} h left join pg_visibility_map('{h}') m
                    on (h.ctid::text::point)[0]::int8=m.blkno""")[0]
        meta['coverage'][h]=[*tally,*full]
        print(h,attempt,tally,full,flush=True)
        if full[1]==0 and full[2]==graph['nodes' if h=='vertex' else 'edges']:break
        time.sleep(0.5)
    else:raise AssertionError(tally)
rows("select pgadj.create_graph_index('social','vertex','edge','C32')")
meta['store_bytes']=rows("select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry")[0]
meta['settings']=dict(rows("select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm')"))
meta['values']=list(map(int,rows('select count(*),sum(creationdate),sum(length(firstname)) from vertex where label_id=1')[0]+rows('select count(*),sum(creationdate) from edge where type_id=1')[0]))
assert meta['values']==load(f'results/neo{m}.json')['config']['values']
rows('checkpoint');print(meta,flush=True)
assert meta['settings']['pgadj.enable_vm']=='on' and meta['settings']['shared_buffers']=='16384'
assert os.sched_getaffinity(db.get_backend_pid())=={0,1}
fields='ns reached expanded examined reads vcount ecount vsum esum vvm evm batched leaves'.split()
def args(x):return f"'social',{x['vid']},{x['depth']},'{x['dir']}',1"
def probe(i,a,check=False):return f"select * from pgadj.g1_bfs({args(work[i])},'{a}',{check})"
def sample(i,a):
    query=probe(i,a)
    t=time.perf_counter_ns()
    data=rows(query)
    elapsed=time.perf_counter_ns()-t
    assert [k for k,v in data]==list(range(len(fields)))
    return dict(zip(fields,[v for k,v in data]),e2e=elapsed)
for i,x in enumerate(work):
    ids=rows('select * from pgadj.bfs('+args(x)+')')
    assert digest(sorted(ids))==x['answer'] and ids==rows(probe(i,'VE',True))
    for a in arms+['VF','EF']:
        verify(i,a,sample(i,a),'pg')
    meta['checks'].append(x['answer'])
def expect_reject(q,code):
    try:rows(q)
    except psycopg2.Error as ex:assert ex.pgcode==code,(code,ex.pgcode,ex)
    else:raise AssertionError('probe accepted an invalid request')
expect_reject(probe(0,'bad'),'55000')
expect_reject("select * from pgadj.g1_bfs('social',1,9,'BOTH',1,'T',false)",'22023')
rows('set pgadj.enable_vm=off')
r=sample(6,'VE')
assert r['vsum']==work[6]['vsum'] and r['esum']==work[6]['esum']
assert r['vcount']==work[6]['reached']+1 and r['ecount']==work[6]['examined']
assert not r['vvm'] and not r['evm']
meta['vm_off']=r
rows('set pgadj.enable_vm=on')
print('PASS F3 FIFO and 25 distance sets, VM off, invalid requests and 175 per-arm checks')
def idx():
    rows('select pg_stat_force_next_flush()')
    rows('select pg_stat_clear_snapshot()')
    return dict(rows("select indexrelname,idx_scan from pg_stat_user_indexes where indexrelname in ('edge_pkey','vertex_pkey')"))
before=idx()
result=run('pg',sample,meta)
after=idx()
assert before==after and len(before)==2,(before,after)
# Added, untimed regression. A HOT update before the graph build must
# select the visible values and a non-ASCII name must count characters.
rows("""create table tv (like vertex including defaults) with(autovacuum_enabled=false);
create table te (like edge including defaults) with(autovacuum_enabled=false);
alter table tv add primary key(vid);alter table te add primary key(eid);
insert into tv(vid,label_id,firstname,creationdate) values (1,1,'X',30),(2,1,'initial',40);
insert into te values(11,1,2,1,50),(12,1,2,1,70);""")
roots=[val("select ctid from tv where vid=2"),val("select ctid from te where eid=11")]
rows("update tv set creationdate=101,firstname='李雷😀' where vid=2; update te set creationdate=103 where eid=11")
now=[val("select ctid from tv where vid=2"),val("select ctid from te where eid=11")]
assert all(x!=y for x,y in zip(roots,now))
rows("select pgadj.create_graph_index('tiny','tv','te','C32')")
def tiny(a):
    return dict(zip(fields,[v for k,v in rows(f"select * from pgadj.g1_bfs('tiny',1,1,'BOTH',1,'{a}',false)")]))
pr=tiny('VE');name=tiny('N')
assert (pr['reached'],pr['examined'],pr['vsum'],pr['esum'],name['vsum'])==(1,2,101,173,3)
rows('select pg_stat_force_next_flush()')
rows('select pg_stat_clear_snapshot()')
hot=dict(rows("select relname,n_tup_hot_upd from pg_stat_user_tables where relname in ('tv','te')"))
assert hot=={'tv':1,'te':1},hot
save(f'results/extra{m}.json',dict(idx_before=before,idx_after=after,roots=roots,visible=now,hot=hot,ve=pr,name=name))
print('PASS no primary-key index scans, HOT + UTF-8 + parallel edge fixture',hot)
db.close()
