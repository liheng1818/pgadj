"""Paired execution of the pinned upstream workloads on disposable databases."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor,wait
from contextlib import ExitStack,closing
import csv
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import random
import statistics
import sys
import threading
import time

import psycopg2

from catalog import cases,generate,generator,parse,schedule
from datasets import stage,directory
from engines import Engine,verify_graph,translate,temporal
from fixture import connect_neo
from telemetry import Meter
from native_export import export

VENDORS=('pgadj','neo4j')


def sha(data):
    return hashlib.sha256(json.dumps(data,sort_keys=True,separators=(',',':')).encode()).hexdigest()


def stats(times):
    values=sorted(times)
    return {'min':values[0],'mean':statistics.mean(values),'max':values[-1],
            **{f'p{p}':values[math.ceil(len(values)*p/100)-1] for p in (50,75,90,95,99,99.9)}}


def run_window(clients,batch,cfg,round_info):
    """Fixed requests are partitioned dynamically. A timed run cycles the same tape."""
    workers=len(clients)
    duration=cfg['duration']
    abort=threading.Event()
    next_index=itertools.count(workers)
    take=threading.Lock()
    completed=[0]*workers
    start=None
    def start_all():
        nonlocal start
        start=time.perf_counter()
    barrier=threading.Barrier(workers,action=start_all,timeout=60)
    def run(i):
        results=[]
        pos=i
        try:
            barrier.wait()
            while not abort.is_set():
                tick=time.perf_counter()
                result,retries=clients[i].execute(batch[pos%len(batch)])
                results.append((pos,result,1000*(time.perf_counter()-tick),retries))
                completed[i]+=1
                with take:
                    if duration and time.perf_counter()-start>=duration:
                        break
                    pos=next(next_index)
                    if not duration and pos>=len(batch):
                        break
            return results,time.perf_counter()
        except Exception:
            abort.set()
            raise
    with closing(Meter(clients[0].vendor)) as meter, ThreadPoolExecutor(max_workers=workers) as pool:
        jobs=[pool.submit(run,i) for i in range(workers)]
        last_count=0
        last_time=0
        while wait(jobs,timeout=cfg['report_interval']).not_done:
            if start is None:
                continue
            now=time.perf_counter()-start
            count=sum(completed)
            meter.sample(count)
            print('interval',clients[0].vendor,count,round((count-last_count)/(now-last_time),2),'qps')
            last_time,last_count=now,count
        rows=sorted(itertools.chain.from_iterable(j.result()[0] for j in jobs))
        elapsed=max(j.result()[1] for j in jobs)-start
        resources=meter.finish(len(rows))
    if not rows or any(r[0]!=i for i,r in enumerate(rows)):
        raise ValueError('Request sequence has gaps')
    results=[r[1] for r in rows]
    round_info.update(completed=len(rows),seconds=elapsed,qps=len(rows)/elapsed,
                      latency_ms=stats([r[2] for r in rows]),retries=sum(r[3] for r in rows),
                      result_sha256=sha(results),rows=sum(r[0] for r in results),
                      per_client=completed,resources=resources)
    return results


def prepared(c,obj):
    q,p=generate(obj,c)
    return c,q,p


def describe(item,cfg):
    c,q,p=item
    adapted=translate(c,q,cfg)
    if c.suite.startswith('ldbc'):
        adapted,_=temporal(adapted,p)
    mode='translated' if q!=adapted else 'cypher'
    if ':L1:L2:L3:' in q:
        mode='mapped-multi-label'
    if q.startswith('CALL '):
        mode='indexed-fulltext'
        if c.suite.startswith('vector'):
            mode='vector-index' if cfg['vector_index'] else 'exact-vector-scan'
    elif c.suite=='load_parquet':
        mode='duckdb-unwind'
    elif c.query=='shortest_path_with_filter' and not cfg['native_filtered_path']:
        mode='pgadj-filtered-expand'
    elif c.query=='bfs_expand_from_source':
        mode='bounded-bfs-64'
    elif c.suite=='pokec_parallel_runtime':
        mode='requested-parallel' if cfg['neo_parallel'] else 'portable-runtime'
    return dict(mode=mode,source=c.dialect,template=q,portable_cypher=adapted if mode in (
        'translated','cypher','portable-runtime','requested-parallel') else None)


def pair(selected,focus,obj,cfg,graph,driver,record,seed):
    wc=record['workers']
    vendors=record['order']
    random.seed(seed)
    n=cfg['count']
    with ExitStack() as stack:
        clients={v:[stack.enter_context(closing(Engine(v,graph,cfg,driver))) for _ in range(wc)] for v in vendors}
        # Exclude lazy Bolt initialization and server round trips to connect.
        for client in clients['neo4j']:
            client.conn.run('RETURN 1').consume()
        if cfg['calibrate']:
            probe=prepared(focus,obj)
            times=[]
            for v in vendors:
                t=time.perf_counter()
                clients[v][0].execute(probe)
                times.append(time.perf_counter()-t)
            n=max(wc,math.ceil(cfg['calibrate']/max(times)))
            record['calibration_seconds']=dict(zip(vendors,times))
        chosen=schedule(selected,focus,cfg,n,seed)
        batch=[prepared(c,obj) for c in chosen]
        record.update(queries=dict(Counter(c.path for c in chosen)),
                      input_sha256=sha([(c.path,q,p) for c,q,p in batch]))
        warm=cfg['warmup']
        if warm is None:
            warm={'cold':0,'hot':wc,'vulcanic':n}[cfg['warm_up']]
        record['warmup']=warm
        for v in vendors:
            for i in range(warm):
                clients[v][i%wc].execute(batch[i%n])
        results={}
        for v in vendors:
            record[v]={}
            results[v]=run_window(clients[v],batch,cfg,record[v])
        # Timed windows can stop at different positions. Replay only the
        # missing suffix outside the measured window to synchronize writes.
        writes=any(c.kind in ('write','update') for c in chosen)
        overlap=min(map(len,results.values()))
        if writes and cfg['duration']:
            target=max(map(len,results.values()))
            for v in vendors:
                record[v]['untimed_catchup']=target-len(results[v])
                for pos in range(len(results[v]),target):
                    results[v].append(clients[v][0].execute(batch[pos%n])[0])
            overlap=target
        record['compared']=overlap
        a,b=(results[v] for v in VENDORS)
        # Interleaved reads of concurrently changing data need not observe
        # identical snapshots. Validate final graph rather than ordering them.
        if writes and len(set(chosen))>1 and wc>1:
            record['check']='final-state'
        elif a[:overlap]!=b[:overlap]:
            i=next(i for i in range(overlap) if a[i]!=b[i])
            raise ValueError(f'Result mismatch request {i} {batch[i%n][0].path}: {a[i]} != {b[i]}')
        else:
            record['check']='results+final-state'
        record['pgadj_over_neo4j']=record['pgadj']['qps']/record['neo4j']['qps']


def parquet(case,cfg):
    import duckdb
    with closing(duckdb.connect(config={'threads':1})) as con:
        if cfg['fixture']=='sample':
            path=Path.cwd()/'sample.parquet'
            con.execute("""COPY (SELECT i AS id,'N'||i AS name,'C' AS city,23 AS age
                           FROM range(12) t(i)) TO 'sample.parquet' (FORMAT PARQUET)""")
        else:
            root=directory(cfg,case) if cfg['data_dir'] else Path(__file__).parent/'native/workloads/resources'
            path=root/'nodes_1m.parquet'
        cfg['parquet']=str(path.resolve(strict=True))
        cfg['parquet_rows']=con.execute('SELECT count(*) FROM read_parquet(?)',[str(path)]).fetchone()[0]
        if not cfg['parquet_rows']:
            raise ValueError('Empty Parquet input')


def prepare(driver):
    if not Path('neo/run/neo4j.pid').is_file() or Path(os.environ['Q']).resolve()!=Path.cwd():
        raise RuntimeError('Use run.sh with a fresh output directory')
    with psycopg2.connect() as db,db.cursor() as cur:
        cur.execute('SHOW data_directory')
        if Path(cur.fetchone()[0]).resolve()!=Path('pg').resolve():
            raise RuntimeError('Unexpected PostgreSQL instance')
        cur.execute('CREATE EXTENSION pgadj')
        cur.execute("SELECT version(),extversion FROM pg_extension WHERE extname='pgadj'")
        pg,pgadj=cur.fetchone()
    for attempt in range(90):
        try:
            driver.verify_connectivity()
            break
        except Exception:
            if attempt==89:
                raise
            time.sleep(1)
    with driver.session(database='neo4j') as s:
        pid=Path('neo/run/neo4j.pid').read_text().strip()
        if str(Path('neo').resolve()).encode() not in Path('/proc',pid,'cmdline').read_bytes():
            raise RuntimeError('Unexpected Neo4j process')
        if s.run('MATCH (n) RETURN n LIMIT 1').single() is not None:
            raise RuntimeError('Neo4j is not empty')
        version=s.run('CALL dbms.components() YIELD versions RETURN versions[0] LIMIT 1').single()[0]
    return dict(postgres=pg,pgadj=pgadj,neo4j=version,upstream=Path(__file__).with_name('UPSTREAM').read_text().strip())


def reset(driver):
    with driver.session(database='neo4j') as s:
        s.run('DROP CONSTRAINT mg_import IF EXISTS').consume()
        s.run('MATCH (n) CALL (n) { DETACH DELETE n } IN TRANSACTIONS OF 5000 ROWS').consume()
        for name, in list(s.run("SHOW INDEXES YIELD name, type WHERE type <> 'LOOKUP' RETURN name")):
            s.run('DROP INDEX `'+name.replace('`','``')+'`').consume()


def save(report):
    Path('report.tmp').write_text(json.dumps(report,indent=2)+'\n')
    Path('report.tmp').replace('report.json')
    with open('comparison.csv','w',newline='') as f:
        out=csv.writer(f)
        out.writerow(['path','fixture','workers','repeat','status','vendor','completed','qps','p50_ms','p95_ms',
                      'p99_ms','retries','cpu_seconds','peak_rss_bytes','pgadj_over_neo4j'])
        for r in report['runs']:
            for v in VENDORS:
                m=r.get(v,{})
                latency=m.get('latency_ms',{})
                resource=m.get('resources',{})
                out.writerow([r['path'],report['plan']['fixture'],r['workers'],r['repeat'],r['status'],v,
                              m.get('completed'),m.get('qps'),*[latency.get(p) for p in ('p50','p95','p99')],
                              m.get('retries'),resource.get('cpu_seconds'),resource.get('rss_peak_sampled'),
                              r.get('pgadj_over_neo4j')])


def failure(report,where,exc):
    error=dict(where=where,error=type(exc).__name__,message=str(exc)[:1500])
    report['errors'].append(error)
    print('FAIL',where,str(exc).splitlines()[0][:240])
    save(report)


def main(cfg):
    selected=cases(cfg['patterns'])
    groups={}
    for c in selected:
        groups.setdefault((c.suite,c.variant),[]).append(c)
    report=dict(plan=cfg.copy(),datasets={},runs=[],templates={},errors=[],status='running')
    with connect_neo() as driver:
        report['versions']=prepare(driver)
        for i,((suite,variant),group) in enumerate(groups.items()):
            name=suite+'/'+variant
            graph='b'+str(i)
            print('LOAD',name)
            try:
                if i:
                    reset(driver)
                if suite=='load_parquet':
                    parquet(group[0],cfg)
                random.seed(cfg['seed'])
                obj=generator(group[0],cfg)
                random.seed(cfg['seed'])
                data=stage(group[0],obj,cfg,graph,driver)
                report['datasets'][name]=data
                if suite=='load_parquet':
                    data['parquet_rows']=cfg['parquet_rows']
                preview=generator(group[0],cfg)
                for c in group:
                    report['templates'][c.path]=describe(prepared(c,preview),cfg)
                targets=group[:1] if cfg['workload_realistic'] else sorted(group,key=lambda c:c.kind in ('write','update'))
                for focus,workers,rep in itertools.product(targets,cfg['threads'],range(cfg['repeat'])):
                    path=name+'/realistic' if cfg['workload_realistic'] else focus.path
                    record=dict(path=path,workers=workers,repeat=rep+1,status='running',
                                order=VENDORS[::-1] if len(report['runs'])%2 else VENDORS)
                    report['runs'].append(record)
                    try:
                        pair(group,focus,obj,cfg,graph,driver,record,cfg['seed']+rep)
                        record['status']='checked'
                        print('CHECK',path,workers,rep+1,record['compared'])
                    except Exception as exc:
                        record['status']='failed'
                        failure(report,path,exc)
                        if cfg['fail_fast']:
                            raise
                data['verified']=verify_graph(data,driver,group[0])
                print('VERIFIED',name,data['verified']['nodes'][0],data['verified']['edges'][0])
            except Exception as exc:
                failure(report,name,exc)
                if cfg['fail_fast']:
                    break
            save(report)
    report['status']='failed' if report['errors'] else 'passed'
    save(report)
    if not report['errors']:
        export(report)
    summary=dict(status=report['status'],suites=len(groups),templates=len(report['templates']),
                 runs=len(report['runs']),errors=len(report['errors']),fixture=cfg['fixture'])
    Path('verified.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(summary)
    return int(bool(report['errors']))


if __name__=='__main__':
    if sys.argv[1]=='--plan-only':
        print(json.dumps(parse(sys.argv[2:]),indent=2))
    elif sys.argv[1]=='upstream':
        sys.exit(main(json.loads(Path('plan.json').read_text())))
    else:
        raise SystemExit('Use run.sh OUTPUT upstream ...')
