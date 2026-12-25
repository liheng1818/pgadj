"""Same SF1 heap. Compare compatible property writes only, no topology changes."""
import time,json,hashlib,statistics,shutil,sys
from pathlib import Path
from load_core import connect
assert __debug__
idx=int(sys.argv[1])
version=('L4','L3','L3','L4')[idx]
sha=hashlib.sha256(Path('build/usr/lib/postgresql/18/lib/pgadj.so').read_bytes()).hexdigest()
assert sha==json.load(open('results/versions.json'))[version+'_so']
keys=list(range(3210200,3220200))
db,c=connect()
c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set statement_timeout='60s'")
c.execute('vacuum vertex')
c.execute('checkpoint')
def verify():
    c.execute("select count(*),count(distinct ts),min(ts),count(*) filter(where ctid=pgadj.vertex_tid('sfadj',vid)) from vertex where vid between 3210200 and 3220199")
    a,b,t,d=c.fetchone()
    assert a==d==len(keys) and b==1,(a,b,d)
    return t
verify()
records=[]
for j in range(10):
    assert shutil.disk_usage('.').free>28*1024**2
    val=99000000+idx*100+j
    c.execute("select pg_current_wal_insert_lsn()::text,num_timed+num_requested from pg_stat_checkpointer")
    lsn,cp=c.fetchone()
    t=time.perf_counter_ns()
    c.execute("select pgadj.mutate('sfadj','vset',%s::bigint[],'ts',%s)",(keys,str(val)))
    res=c.fetchone()[0]
    elapsed=time.perf_counter_ns()-t
    assert res['changed']==len(keys)
    c.execute("select pg_wal_lsn_diff(pg_current_wal_insert_lsn(),%s),num_timed+num_requested from pg_stat_checkpointer",(lsn,))
    wal,end=c.fetchone()
    records.append([version,idx,j,elapsed,int(wal),end-cp,res['owners'],res['hot']])
assert verify()==val
db.close()
Path('results/cross-'+str(idx)+'.json').write_text(json.dumps(records,indent=1))
print('PASS',idx,version,statistics.median(x[3] for x in records[3:])/1e6,'ms',shutil.disk_usage('.').free//1048576,'MiB')
