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
mode=sys.argv[1]
sql("set pgadj.dense_layout="+dict(A="paired",B="direct",C="direct")[mode])
extra=",array['id','firstname','lastname']" if mode=='C' else ""
info=val(f"select pgadj.create_graph_index('social','vertex','edge','C32',1,'property_value','creationdate'{extra})")
if mode=='C':assert info['node_include']==['id','firstname','lastname']
assert info['coverage'] and info['vertex_coverage']
meta['graph']=info
meta['store_bytes']=sql('select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense) from pgadj.registry')[0]
meta['settings']=dict(sql("select name,setting from pg_settings where name in ('server_version','block_size','shared_buffers','work_mem','max_parallel_workers_per_gather','jit','fsync','synchronous_commit','data_checksums','full_page_writes','pgadj.enable_vm')"))
print(meta['counts'],meta['settings'],meta['visibility'],meta['store_bytes'],flush=True)
sql('checkpoint')
counters={}
for z in load('../g1/results/work.json'):
    a=sql("select * from pgadj.bfs('social',%s,%s,%s,1)",(z['vid'],z['depth'],z['dir']))
    assert sha(str(sorted(a)).encode())==z['answer']
    s=val('select pgadj.last_scan()')
    entry=counters.setdefault(z['query'],{'directories':0,'leaves':0})
    for k in entry:entry[k]+=s[k]
save('results/phase'+mode+'.json',dict(meta=meta,counters=counters))
print(counters)
db.close()
