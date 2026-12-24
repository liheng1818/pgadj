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
sql("set default_transaction_read_only=on")
q=pgquery.templates();meta['queries']=q
for k,text in q.items():sql('prepare q_'+k+' as '+text)
def query(a,args,profile=False):
    params=pgquery.vals(a,args)
    cmd='execute q_'+a+'('+','.join(['%s']*len(params))+')'
    if profile:cmd='explain (analyze,buffers,format json,timing off) '+cmd
    return sql(cmd,params)
if os.environ.get('PG_PAIRED')=='1':
    import pairs
    pairs.paired(meta,sql,val)
    db.close()
    sys.exit(0)
run('pg',meta,query)
plans={};stats={}
for a,ls in cases.items():
    plans[a]=[];stats[a]=[]
    for i,c in enumerate(ls):
        validate(a,i,query(a,c['args']))
        st=val('select pgadj.last_scan()')
        stats[a].append(st)
        plans[a].append(query(a,c['args'],True)[0][0][0])
    print(a,'profiled')
save('results/pg-plans.json',plans)
# last_scan is per call. Independently replay each unmodified WORK_AT
# lookup on its actual company, outside the timed run, to count heap work.
diag=[]
for i,c in enumerate(cases['WE']):
    co=sql("""select x.neighbor from vertex c cross join lateral pgadj.walk('social',c.vid,'IN',6) x
       join vertex o on o.vid=x.neighbor and o.label_id=6 where c.label_id=4 and c.name=%s""",(c['args']['countryName'],))
    result=[]
    for (u,) in co:
        jobs=sql("select neighbor,edge_value from pgadj.walk_property('social',%s,'IN',4)",(u,))
        st=val('select pgadj.last_scan()')
        result.append(dict(rows=len(jobs),years=sum(j[1] for j in jobs),stats=st))
    assert [sum(x[k] for x in result) for k in ['rows','years']]==c['sum']
    diag.append(result)
save('results/pg-counters.json',dict(last=stats,work_at=diag))
db.close()
