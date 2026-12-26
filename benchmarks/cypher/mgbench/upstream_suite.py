"""Paired execution of the pinned upstream workloads on disposable databases."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor,wait
from contextlib import ExitStack,closing,nullcontext
import csv
import hashlib
import itertools
import json
import math
import os
from host_config import cpu_list
from pathlib import Path
import platform
import shutil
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
from calibration import calibrate
from isolation import reset,restart,after_write,drop_graph
from native_export import export

VENDORS=('pgadj','neo4j')


def sha(data):
    return hashlib.sha256(json.dumps(data,sort_keys=True,separators=(',',':')).encode()).hexdigest()


def stats(times):
    values=sorted(times)
    return {'min':values[0],'mean':statistics.mean(values),'max':values[-1],
            **{f'p{p}':values[math.ceil(len(values)*p/100)-1] for p in (50,75,90,95,99,99.9)}}


def run_window(clients,batch,cfg,round_info,validate=False):
    """Fixed requests are partitioned dynamically. A timed run cycles the same tape."""
    workers=len(clients)
    duration=None if validate else cfg['duration']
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
                result,retries=clients[i].execute(batch[pos%len(batch)],validate=validate)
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
    with (nullcontext() if validate else closing(Meter(clients[0].vendor))) as meter, ThreadPoolExecutor(max_workers=workers) as pool:
        jobs=[pool.submit(run,i) for i in range(workers)]
        last_count=0
        last_time=0
        while wait(jobs,timeout=cfg['report_interval']).not_done:
            if start is None or validate:
                continue
            now=time.perf_counter()-start
            count=sum(completed)
            meter.sample(count)
            print('interval',clients[0].vendor,count,round((count-last_count)/(now-last_time),2),'qps')
            last_time,last_count=now,count
        rows=sorted(itertools.chain.from_iterable(j.result()[0] for j in jobs))
        elapsed=max(j.result()[1] for j in jobs)-start
        resources=None if validate else meter.finish(len(rows))
    if not rows or any(r[0]!=i for i,r in enumerate(rows)):
        raise ValueError('Request sequence has gaps')
    round_info.update(completed=len(rows),retries=sum(r[3] for r in rows),per_client=completed)
    if validate:
        results=[r[1] for r in rows]
        round_info.update(result_sha256=sha(results),rows=sum(r[0] for r in results))
        return results
    round_info.update(seconds=elapsed,qps=len(rows)/elapsed,
                      latency_ms=stats([r[2] for r in rows]),resources=resources)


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
    elif c.query=='bfs_expand_from_source':
        mode='bounded-bfs-64'
    elif c.suite=='pokec_parallel_runtime':
        mode='requested-parallel' if cfg['neo_parallel'] else 'portable-runtime'
    return dict(mode=mode,source=c.dialect,template=q,portable_cypher=adapted if mode in (
        'translated','cypher','portable-runtime','requested-parallel') else None)


def pair(selected,focus,cfg,meta,driver,record,seed,validate):
    """A verification pass never contributes samples to the performance report."""
    wc=record['workers']
    vendors=record['order']
    graph=meta['graph']
    n=cfg['count']
    if validate and cfg['phase']=='both' and not (cfg['workload_realistic'] or cfg['workload_mixed']):
        n=min(n,max(cfg['threads']))
    if not validate and cfg['calibrate']:
        details={}
        for vendor in vendors:
            with closing(Engine(vendor,graph,cfg,driver)) as client:
                details[vendor]=calibrate(client,generator(focus,cfg),focus,cfg,cfg['namespace'])
            if focus.kind in ('write','update') and not details[vendor]['cache_hit']:
                after_write(meta,cfg,driver,focus,False)
        record['calibration']=details
        n=min(entry['count'] for entry in details.values())
    obj=generator(focus,cfg)
    random.seed(seed)
    chosen=schedule(selected,focus,cfg,n,seed)
    batch=[prepared(c,obj) for c in chosen]
    writes=any(c.kind in ('write','update') for c in chosen)
    record.update(queries=dict(Counter(c.path for c in chosen)),writes=writes,
                  input_sha256=sha([(c.path,q,p) for c,q,p in batch]))
    if cfg['isolation']=='restart':
        restart(driver)
    warm=cfg['warmup']
    if warm is None:
        warm={'cold':0,'hot':wc,'vulcanic':n}[cfg['warm_up']]
    record['warmup']=0 if validate else warm
    with ExitStack() as stack:
        clients={v:[stack.enter_context(closing(Engine(v,graph,cfg,driver))) for _ in range(wc)] for v in vendors}
        for client in clients['neo4j']:
            client.conn.run('RETURN 1').consume()
        if not validate and warm:
            for v in vendors:
                for i in range(warm):
                    clients[v][i%wc].execute(batch[i%n],validate=False)
            if writes:
                after_write(meta,cfg,driver,focus,False)
        results={}
        for v in vendors:
            record[v]={}
            results[v]=run_window(clients[v],batch,cfg,record[v],validate)
    if validate:
        a,b=(results[v] for v in VENDORS)
        if writes and len(set(chosen))>1 and wc>1:
            record['check']='final-state'
            record['compared']=0
        else:
            if a!=b:
                i=next(i for i in range(n) if a[i]!=b[i])
                raise ValueError(f'Result mismatch request {i} {batch[i][0].path}: {a[i]} != {b[i]}')
            record['compared']=n
            record['check']='results+final-state'
    else:
        record['pgadj_over_neo4j']=record['pgadj']['qps']/record['neo4j']['qps']
    if writes:
        record['write_check']=after_write(meta,cfg,driver,focus,validate)
        check=record['write_check']
        if validate and check.get('scope')=='pokec-changes' and len(set(chosen))==1:
            # Two empty results can agree even when both databases skipped a write.
            c=chosen[0]
            if c.kind=='update':
                expected=(len({params['id'] for _,_,params in batch}),0)
            elif c.query=='pattern':
                expected=(2*n,n)
            elif c.query=='edge' or 'edge_write' in c.query:
                expected=(0,n)
            else:
                expected=(n*100 if c.query=='unwind_range_vertex_write' else n,0)
            actual=check['nodes'][0],check['edges'][0]
            if actual!=expected:
                raise ValueError(f'Pokec write effects {actual}, expected {expected}')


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


def machine():
    def read(path):
        try:
            return Path(path).read_text().strip()
        except OSError:
            return None
    return dict(platform=platform.platform(),python=platform.python_version(),
                pgadj_sha256=Path('builds.sha256').read_text().split()[0],
                server_cpus=cpu_list(os.environ["DB_CPUS"]),client_cpus=sorted(os.sched_getaffinity(0)),
                cpu_max=read('/sys/fs/cgroup/cpu.max'),memory_max=read('/sys/fs/cgroup/memory.max'),
                memory_mib={k:int(os.environ[k]) for k in ('PG_SHARED_MB','NEO_HEAP_MB','NEO_PAGECACHE_MB')},
                free_disk_bytes=shutil.disk_usage('.').free)


def save(report):
    Path('report.tmp').write_text(json.dumps(report,indent=2)+'\n')
    Path('report.tmp').replace('report.json')
    if report['validation']:
        with open('validation.csv','w',newline='') as f:
            out=csv.writer(f)
            out.writerow(['path','workers','repeat','status','check','compared','pgadj_rows','neo4j_rows',
                          'pgadj_retries','neo4j_retries','input_sha256'])
            for row in report['validation']:
                out.writerow([row.get(k) for k in ('path','workers','repeat','status','check','compared')]+
                             [row.get(v,{}).get(k) for k in ('rows','retries') for v in VENDORS]+[row.get('input_sha256')])
    if not report['runs']:
        return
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
    groups={}
    for c in cases(cfg['patterns']):
        groups.setdefault((c.suite,c.variant),[]).append(c)
    report=dict(plan=cfg.copy(),datasets={},validation=[],runs=[],templates={},errors=[],status='running',
                sources=json.loads(Path('sources.json').read_text()),machine=machine())
    phases={'both':(True,False),'validate':(True,),'measure':(False,)}[cfg['phase']]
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
                print('LOADED',name,data['vertices'],data['edges'],data['sha256'])
                if suite=='load_parquet':
                    data['parquet_rows']=cfg['parquet_rows']
                cfg['namespace']=sha([report['versions'],data['sha256'],cfg['fixture'],cfg['database_workers'],
                    cfg['neo_parallel'],cfg['vector_index'],cfg['isolation'],os.uname().nodename,
                    {k:v for k,v in report['machine'].items() if k!='free_disk_bytes'}])
                preview=generator(group[0],cfg)
                for c in group:
                    report['templates'][c.path]=describe(prepared(c,preview),cfg)
                targets=group[:1] if cfg['workload_realistic'] else sorted(group,key=lambda c:c.kind in ('write','update'))
                for validate in phases:
                    output=report['validation' if validate else 'runs']
                    if not validate and report['errors']:
                        break
                    for focus,workers,rep in itertools.product(targets,cfg['threads'],range(cfg['repeat'])):
                        path=name+'/realistic' if cfg['workload_realistic'] else focus.path
                        record=dict(path=path,workers=workers,repeat=rep+1,status='running',
                                    order=VENDORS[::-1] if len(output)%2 else VENDORS)
                        output.append(record)
                        try:
                            pair(group,focus,cfg,data,driver,record,cfg['seed']+rep,validate)
                            record['status']='checked' if validate else 'measured'
                            print('CHECK' if validate else 'MEASURE',path,workers,rep+1,
                                  record['pgadj']['completed'],record['neo4j']['completed'])
                        except Exception as exc:
                            record['status']='failed'
                            failure(report,path,exc)
                            # Never continue on a potentially dirty graph.
                            if cfg['fail_fast'] or record.get('writes',True):
                                raise
                    if validate:
                        data['verified']=verify_graph(data,driver,group[0])
                        if (data['verified']['nodes'][0],data['verified']['edges'][0])!=(data['vertices'],data['edges']):
                            raise ValueError('Graph not restored to initial size after validation')
                        print('VERIFIED',name,data['verified']['nodes'][0],data['verified']['edges'][0])
                    save(report)
                drop_graph(data)
            except Exception as exc:
                failure(report,name,exc)
                if cfg['fail_fast']:
                    break
            save(report)
    report['status']='failed' if report['errors'] else 'passed'
    save(report)
    if not report['errors'] and report['runs']:
        export(report)
    summary=dict(status=report['status'],suites=len(groups),templates=len(report['templates']),
                 validation_windows=len(report['validation']),runs=len(report['runs']),
                 errors=len(report['errors']),fixture=cfg['fixture'],phase=cfg['phase'])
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
