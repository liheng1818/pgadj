"""Paired warm executions, no cache resets, no PGADJ_TEST instrumentation."""
import json,statistics,time,threading
import accept as t
from accept import rows,val,note
from node import build,drop,sizes
import degree

def counters():
    rows('select pg_stat_force_next_flush()')
    return rows("""select pg_stat_get_blocks_fetched(node),pg_stat_get_blocks_fetched(rxd),
        pg_stat_get_blocks_fetched(dense),pg_stat_get_numscans('vertex_pkey'::regclass),
        pg_stat_get_numscans('edge_pkey'::regclass),pg_stat_get_blocks_fetched(v),
        pg_stat_get_blocks_fetched(e)
        from pgadj.registry where name='social'""")[0]

def pair(name,sql,expected,vc,ec,runs=8):
    times={'off':[],'on':[]}
    stats={}
    delta={}
    for i in range(runs+2):
        for flag in (('off','on') if i%2==0 else ('on','off')):
            rows("set pgadj.enable_vm="+flag)
            if i==0: before=counters()
            start=time.perf_counter_ns()
            got=rows(sql)
            ms=(time.perf_counter_ns()-start)/1e6
            if i==0: delta[flag]=[b-a for a,b in zip(before,counters())]
            assert got==[expected],(name,got,expected)
            s=val("select pgadj.last_scan()")
            if flag=='on':
                assert (s['vertex_vm'],s['edge_vm'],s['vertex_heap'],s['edge_heap'])==(vc,ec,0,0),s
            else:
                assert (s['vertex_heap'],s['edge_heap'],s['vertex_vm'],s['edge_vm'])==(vc,ec,0,0),s
            assert stats.setdefault(flag,s)==s
            if i>=2:times[flag].append(round(ms,5))
    for k in ['rows','method','branches','leaves','probes','directories','result_spilled','result_bytes']:
        assert stats['off'][k]==stats['on'][k],k
    for d in delta.values():assert d[3:5]==[0,0],d
    # pg_stat_get_tuples_fetched counts executor index paths, not the
    # standalone Table AM callback. Block requests include the VM fork.
    # Here each relation's VM fits in a single pinned buffer. The off arm
    # resets its heap pin per tuple and so issues exactly one read per root.
    assert delta['on'][5:]==[1,1] and delta['off'][5:]==[vc,ec],delta
    assert delta['on'][:5]==delta['off'][:5]
    m={k:statistics.median(v) for k,v in times.items()}
    note('VM06',name=name,median_ms=m,speedup=m['off']/m['on'],result=expected,table_stats=delta,
         timings=times,scan=stats,sql=sql)
    (t.root/'build/vmbench.json').write_text(json.dumps(t.events,indent=2))

def prepare(shape):
    table_info={}
    for h in ['vertex','edge']:
        rows("alter table "+h+" set (autovacuum_enabled=false)")
        rows("vacuum (analyze) "+h)
        blocks=val("select pg_relation_size(%s)/8192",(h,))
        av=val("select all_visible from pg_visibility_map_summary(%s)",(h,))
        assert blocks==av,(h,blocks,av)
        table_info[h]=dict(blocks=blocks,all_visible=av)
    rows("checkpoint")
    s=build('C32')
    rows("checkpoint")
    note('fixtures',shape=shape,tables=table_info,vertices=s['build_vertex_roots'],
         edges=s['build_edge_roots'],bytes=sizes())

def run():
    degree.fixture()
    rows('create extension pg_visibility')
    prepare('star')
    for v,n,step in [(2,100000,10),(1,1000000,1)]:
        pair(f'walk-{n}',f"select count(*),sum(neighbor) from pgadj.walk('social',{v},'OUT',1)",
             (n,step*n*(n+1)//2+4*n),1,n)
        pair(f'degree-{n}',f"select pgadj.degree('social',{v},'OUT',1)",(n,),1,n)
    pair("point","select count(*),sum(neighbor) from pgadj.walk_into('social',1,765434,'OUT',1)",
         (1,765434),1,1,40)
    pair("merge","select count(*),sum(neighbor) from pgadj.common('social',1,3,1,'OUT','merge')",
         (100000,50000900000),2,1100000)
    pair("seek","select count(*),sum(neighbor) from pgadj.common('social',1,4,1,'OUT','auto')",
         (64,20800256),2,128,40)
    drop()
    rows('truncate vertex,edge')
    n=(7**7-1)//6
    rows(f"""insert into vertex select i,1 from generate_series(1,{n}) i;
            insert into edge select i-1,(i-2)/7+1,i,1 from generate_series(2,{n}) i""")
    prepare('7-ary tree, 6 hops')
    expect=[(i,7**i) for i in range(1,7)]
    for mode in ('off','on'):
        rows('set pgadj.enable_vm='+mode)
        assert rows("select distance,count(*) from pgadj.bfs('social',1,6,'OUT',1) group by 1 order by 1")==expect
        assert val("""select bool_and(neighbor between (power(7::numeric,distance)-1)/6+1
                   and (power(7::numeric,distance+1)-1)/6)
                   from pgadj.bfs('social',1,6,'OUT',1)""")
    pair("bfs-6","select count(*),sum(neighbor),sum(distance) from pgadj.bfs('social',1,6,'OUT',1)",
        (n-1,n*(n+1)//2-1,sum(i*7**i for i in range(1,7))),n,n-1)
    drop()

if __name__=='__main__':
    monitor=threading.Thread(target=degree.monitor,daemon=True)
    monitor.start()
    try:
        run()
    finally:
        degree.stop.set()
        monitor.join()
    note('resources',**degree.stats)
    (t.root/'build/vmbench.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
