"""VM07. Mix all-visible and dirty blocks by genuine pre-binding HOT updates."""
import json,statistics,time
import accept as t
from accept import rows,val,note
from node import build,drop
from vmbench import counters

rows("""set statement_timeout='120s';set work_mem='8MB';
create extension pgadj;create extension pg_visibility;
create table vertex(vid bigint primary key,label_id int not null) with(autovacuum_enabled=false);
create table edge(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,
  p int not null) with(fillfactor=70,autovacuum_enabled=false);
insert into vertex select i,1 from generate_series(1,100001)i;
insert into edge select i,1,i+1,1,0 from generate_series(1,100000)i""")
rows('vacuum (analyze) vertex')
rows('vacuum (analyze) edge')
rows("""create temp table first_on_page as
     select (ctid::text::point)[0]::int blk,min(eid) eid from edge group by 1""")
pages=val("select count(*) from first_on_page")
prior=100
sql="select pgadj.degree('social',1,'OUT',1)"
for pct in [100,90,75,50,25,0,100]:
    if pct==100 and prior==0:
        rows('vacuum (analyze) edge')
    changed=0
    if pct<prior:
        changed=val("""with changed as (
        update edge e set p=1 from first_on_page f where f.eid=e.eid
        and (f.blk*37)%%100>=%s and (f.blk*37)%%100<%s returning e.eid)
        select count(*) from changed""",(pct,prior))
    prior=pct
    build()
    av=val("select all_visible from pg_visibility_map_summary('edge')")
    hits=val("""select count(*) from edge e join pg_visibility_map('edge') m
                on (e.ctid::text::point)[0]::int8=m.blkno where m.all_visible""")
    assert abs(100*hits/100000-pct)<1,(pct,hits)
    if pct in (0,100):assert hits==1000*pct
    samples={'off':[],'on':[]}
    blocks={}
    seen={}
    for rep in range(14):
        for mode in (('off','on') if rep%2==0 else ('on','off')):
            rows("set pgadj.enable_vm="+mode)
            if rep==0:before=counters()
            start=time.perf_counter_ns()
            result=val(sql)
            elapsed=round((time.perf_counter_ns()-start)/1e6,5)
            if rep==0:blocks[mode]=[y-x for x,y in zip(before,counters())]
            s=val('select pgadj.last_scan()')
            assert result==100000 and s['rows']==100000 and s['result_bytes']==0
            assert s['edge_vm']==(hits if mode=='on' else 0)
            assert s['edge_vm']+s['edge_heap']==100000
            assert s['vertex_vm']==int(mode=='on')
            assert seen.setdefault(mode,s)==s
            if rep>=2:samples[mode].append(elapsed)
    assert blocks['off'][:5]==blocks['on'][:5] and blocks['off'][5:]==[1,100000]
    assert blocks['on'][5:]==[1,100001-hits],blocks
    med={k:statistics.median(v) for k,v in samples.items()}
    note('VM07',pct=pct,visible_entries=hits,fetches=100000-hits,median_ms=med,
         speedup=med['off']/med['on'],changed=changed,all_visible=av,pages=pages,
         blocks=blocks,timings=samples,scan=seen,sql=sql)
    drop()
rows("select pg_stat_force_next_flush()")
updates,hot=rows("select n_tup_upd,n_tup_hot_upd from pg_stat_user_tables where relname='edge'")[0]
assert updates==hot==pages,(updates,hot,pages)
note('updates',total=updates,hot=hot,pages=pages)
(t.root/'build/vmcoverage.json').write_text(json.dumps(t.events,indent=2))
t.db.close()
