"""SF1 post-run diagnostics. ABBA client list vs server-side series, same AM and heap."""
import time,json,statistics,shutil,re
from pathlib import Path
from load_core import connect
assert __debug__
db,c=connect()
c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set statement_timeout='120s'")
keys=list(range(3210200,3220200))
def verify():
    c.execute("select count(*),count(distinct ts),min(ts),count(*) filter(where ctid=pgadj.vertex_tid('sfadj',vid)) from vertex where vid between 3210200 and 3220199")
    a,b,t,d=c.fetchone()
    assert a==d==len(keys) and b==1,(a,b,d)
    return t
def update(mode,val):
    if mode=='array':
        c.execute("select pgadj.mutate('sfadj','vset',%s::bigint[],'ts',%s)",(keys,str(val)))
    else:
        c.execute("select pgadj.mutate('sfadj','vset',ARRAY(SELECT generate_series(%s::bigint,%s::bigint)),'ts',%s)",(keys[0],keys[-1],str(val)))
    return c.fetchone()[0]
records=[]
for idx,mode in enumerate(['array','series','series','array']):
    c.execute('vacuum vertex')
    c.execute('checkpoint')
    verify()
    for j in range(10):
        assert shutil.disk_usage('.').free>40*1024**2
        val=99000000+idx*100+j
        c.execute("select pg_current_wal_insert_lsn()::text,num_timed+num_requested from pg_stat_checkpointer")
        lsn,cp=c.fetchone()
        t=time.perf_counter_ns()
        res=update(mode,val)
        elapsed=time.perf_counter_ns()-t
        assert res['changed']==len(keys)
        c.execute("select pg_wal_lsn_diff(pg_current_wal_insert_lsn(),%s),num_timed+num_requested from pg_stat_checkpointer",(lsn,))
        wal,end=c.fetchone()
        records.append([mode,idx,j,elapsed,int(wal),end-cp,res['owners'],res['hot']])
    assert verify()==val
    print('PASS',idx,mode,statistics.median(x[3] for x in records[-7:])/1e6,'ms',shutil.disk_usage('.').free//1048576,'MiB')
Path('results/isolate.json').write_text(json.dumps(records))
# Separate from all timed runs. Capture only the managed UPDATE and parent plan.
c.execute("""load 'auto_explain';set auto_explain.log_level='notice';set auto_explain.log_analyze=on;
set auto_explain.log_timing=off;set auto_explain.log_buffers=on;set auto_explain.log_wal=on;
set auto_explain.log_nested_statements=on;set auto_explain.log_parameter_max_length=0;
set auto_explain.log_min_duration='0ms'""")
plans=[]
for i in range(6):
    db.notices.clear()
    ans=update('series',109000000+i)
    assert ans['changed']==len(keys)
    plans.append([s.strip() for s in db.notices if 'Query Text: UPDATE ONLY' in s or "Query Text: select pgadj.mutate" in s])
Path('results/diagnosis.json').write_text(json.dumps(plans,indent=2))
print("nested plans",len(plans[-1]))
db.close()
