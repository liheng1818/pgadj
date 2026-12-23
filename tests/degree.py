"""D04 and D08. Ordinary build, one PG instance, no test hooks or cache drops."""
import json,shutil,statistics,sys,threading,time
from pathlib import Path
import accept as t
from accept import rows,val,note
from node import build,drop,sizes

layout=sys.argv[1] if len(sys.argv)>1 else 'C32'
assert layout in ('C32','W64')
stats={'min_free':shutil.disk_usage(t.data).free,'peak_rss':0,'peak_anon':0}
stop=threading.Event()
pid=t.db.get_backend_pid()
def monitor():
    while not stop.wait(.1):
        stats['min_free']=min(stats['min_free'],shutil.disk_usage(t.data).free)
        f=Path(f'/proc/{pid}/status')
        if not f.exists():break
        for line in f.read_text().splitlines():
            if line.startswith(('RssAnon:','VmRSS:')):
                name='peak_anon' if line.startswith('RssAnon:') else 'peak_rss'
                stats[name]=max(stats[name],int(line.split()[1])*1024)
        if stats['min_free']<50*1024**2:
            t.db.cancel()
            break

def fixture():
    rows("""set statement_timeout='600s'; set work_mem='8MB';set log_temp_files=0;
      set maintenance_work_mem='32MB';set max_parallel_workers_per_gather=0;set max_parallel_maintenance_workers=0;
      create extension pgadj;
      create table vertex(vid bigint not null,label_id int not null);
      create table edge(eid bigint not null,src bigint not null,dst bigint not null,type_id int not null);
      insert into vertex select i,1 from generate_series(1,1000004) i;
      insert into edge select i,1,i+4,1 from generate_series(1,1000000) i;
      insert into edge select i+1000000,2,10*i+4,1 from generate_series(1,100000) i;
      insert into edge select i+1100000,3,10*i+4,1 from generate_series(1,100000) i;
      insert into edge select i+1200000,4,10000*i+4,1 from generate_series(1,64) i;
      alter table vertex add primary key(vid);
      alter table edge add primary key(eid);
      analyze vertex;analyze edge""")
    rows("checkpoint")
    config=dict(rows("select name,setting from pg_settings where name in ('server_version','shared_buffers','work_mem','maintenance_work_mem','jit','fsync','synchronous_commit','full_page_writes','data_checksums','block_size','max_wal_size')"))
    assert all(config[k]=='on' for k in ['fsync','synchronous_commit','full_page_writes','data_checksums'])
    heaps=rows("select pg_total_relation_size('vertex'),pg_total_relation_size('edge')")[0]
    note('D04',config=config,heaps_with_pk=heaps,vertices=1000004,edges=1200064,free=shutil.disk_usage(t.data).free)

def timed(label,sql,count,checksum,method,fill,runs=5):
    samples=[]
    prior=None
    for i in range(runs+2):
        start=time.perf_counter_ns()
        result=rows(sql)[0]
        ms=(time.perf_counter_ns()-start)/1e6
        measure=val('select pgadj.last_scan()')
        assert tuple(map(int,result))==(count,checksum), (label,result)
        assert measure['method']==method and measure['rows']==count,(label,measure)
        if method=='all':
            assert not measure['branches'] and measure['checks']==count
            if count>=1000000:assert measure['result_spilled']
        if method=='into':
            assert measure['leaves']==1 and measure['checks']==1 and measure['branches'] in (1,2)
        if method=='merge':assert measure['branches']==0 and measure['probes']==0
        if method=='seek':assert measure['probes']==64 and measure['leaves']<=128
        if prior:assert measure==prior
        prior=measure
        if i>=2:samples.append(round(ms,4))
    note('D04',label=label,fill=fill,sql=sql,count=count,sum_neighbor=checksum,stats=prior,
         hot_ms=samples,median_ms=statistics.median(samples))

def run(fill):
    rows(f"set pgadj.dense_fill='{fill}'")
    offset=t.log.stat().st_size
    before=val("select pg_current_wal_insert_lsn()::text")
    start=time.monotonic()
    graph=build(layout)
    elapsed=time.monotonic()-start
    assert graph['build_edge_roots']==1200064 and graph['build_vertex_roots']==1000004
    wal=val("select pg_wal_lsn_diff(pg_current_wal_insert_lsn(),%s)::bigint",(before,))
    evidence=[s.split('LOG:')[-1].strip() for s in t.log.read_text()[offset:].splitlines() if 'pgadj sorted incidences=' in s]
    assert len(evidence)==1 and 'space=Disk' in evidence[0] and 'owner_spill=0 ' not in evidence[0]
    rows('checkpoint')
    info=[val("select pgadj.dense_info('social',%s,1)",(v,))['groups'][0] for v in (1,2)]
    assert [g['physical'] for g in info]==[1000000,100000] and info[0]['height']==3
    note('D08',fill=fill,seconds=round(elapsed,3),wal_delta=wal,sizes=sizes(),groups=info,sort=evidence[0],
         free=shutil.disk_usage(t.data).free)
    for v,n,step in [(2,100000,10),(1,1000000,1)]:
        # A separate ordinal check proves the exact row sequence, including
        # parallel-edge identity. It is excluded from the timed statements.
        exact=val(f"""select count(*)={n} and bool_and(neighbor=4+ordinality*{step}
          and eid=ordinality+{0 if v==1 else 1000000} and dir='OUT' and type_id=1)
          from pgadj.expand('social',{v},'OUT',1) with ordinality""")
        assert exact
        note('D08',fill=fill,verified_by_position=n)
        label=str(n)
        sel="select count(*),sum(neighbor) from pgadj."
        timed(label+' all',sel+f"expand('social',{v},'OUT',1)",n,step*n*(n+1)//2+4*n,'all',fill)
        timed(label+' into',sel+f"expand_into('social',{v},765434,'OUT',1)",1,765434,'into',fill,15)
        if fill==90:
            timed(label+' merge',sel+f"common('social',{v},3,1,'OUT','merge')",100000,
                  10*100000*100001//2+400000,'merge',fill)
            timed(label+' skew-merge',sel+f"common('social',{v},4,1,'OUT','merge')",64,
                  10000*64*65//2+256,'merge',fill)
            timed(label+' seek',sel+f"common('social',{v},4,1,'OUT','auto')",64,
                  10000*64*65//2+256,'seek',fill)
    drop()
    rows('checkpoint')

if __name__=='__main__':
    thread=threading.Thread(target=monitor,daemon=True)
    thread.start()
    try:
        fixture()
        run(90)
        run(70)
    finally:
        stop.set()
        thread.join()
        print('resource sample',stats)
    note('D08',resources=stats)
    if layout=='W64':
        wide={'D10':[{'layout':layout,'queries':t.events['D04'],'builds':t.events['D08']}]}
        (t.root/'build/wide.json').write_text(json.dumps(wide,indent=2))
    else:
        (t.root/'build/degree.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
