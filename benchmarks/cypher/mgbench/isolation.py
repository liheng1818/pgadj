"""Restore state between windows on the disposable instances owned by run.sh."""
from contextlib import closing
from pathlib import Path
import os
import signal
import subprocess
import time

import psycopg2

from datasets import safe, stage
from engines import Engine, verify_graph


def restart(driver):
    # The launcher and prepare() have verified both servers. Check ownership
    # again before touching either process. Do not flush the OS page cache.
    home=Path.cwd()/'neo'
    pg=Path.cwd()/'pg'
    if Path(os.environ['Q']).resolve()!=Path.cwd() or Path(os.environ['NEO4J_HOME'])!=home:
        raise RuntimeError('Refusing to restart a non-disposable instance')
    pidfile=home/'run/neo4j.pid'
    pid=int(pidfile.read_text().strip())
    pgpid=int((pg/'postmaster.pid').read_text().splitlines()[0])
    for number,folder in ((pid,home),(pgpid,pg)):
        if str(folder).encode() not in Path('/proc',str(number),'cmdline').read_bytes():
            raise RuntimeError('Unexpected service PID')
    os.kill(pid,signal.SIGTERM)
    for _ in range(240):
        if not pidfile.exists():
            break
        time.sleep(.25)
    else:
        raise TimeoutError('Waiting for Neo4j shutdown')
    prefix=['taskset','-c',os.environ['DB_CPUS']]
    subprocess.run(prefix+['pg_ctl','-D',str(pg),'-m','fast','-l',str(Path.cwd()/'pg.log'),
                           '-w','restart'],check=True)
    subprocess.run(prefix+[str(home/'bin/neo4j'),'start'],check=True)
    for attempt in range(90):
        try:
            driver.verify_connectivity()
            with driver.session(database='neo4j') as session:
                session.run('CALL db.awaitIndexes(120)').consume()
            return
        except Exception:
            if attempt==89:
                raise
            time.sleep(1)


def reset(driver):
    with driver.session(database='neo4j') as s:
        s.run('DROP CONSTRAINT mg_import IF EXISTS').consume()
        s.run('MATCH (n) CALL (n) { DETACH DELETE n } IN TRANSACTIONS OF 5000 ROWS').consume()
        for name, in list(s.run("SHOW INDEXES YIELD name, type WHERE type <> 'LOOKUP' RETURN name")):
            s.run('DROP INDEX `'+name.replace('`','``')+'`').consume()


def drop_graph(meta):
    graph=safe(meta['graph'])
    with closing(psycopg2.connect()) as db,db,db.cursor() as cur:
        cur.execute("SELECT pgadj.drop_graph_index(%s)",(graph,))
        cur.execute(f'DROP TABLE e_{graph},v_{graph}')


def undo_pokec(meta,cfg,driver):
    """Only the pinned Pokec generator can use this inverse mutation list."""
    graph=safe(meta['graph'])
    for vendor in ('pgadj','neo4j'):
        with closing(Engine(vendor,graph,cfg,driver)) as engine:
            for q in ('MATCH (a)-[r:Temp]->(b) DELETE r',
                      'MATCH (a)-[r:TempEdge]->(b) DELETE r',
                      'MATCH (n:UserTemp) DELETE n',
                      'MATCH (n:L1) DELETE n',
                      'MATCH (n:Empty) DELETE n',
                      'MATCH (n:User) WHERE n.property IS NOT NULL SET n.property=null'):
                list(engine.cypher(q,{}))
    with closing(psycopg2.connect()) as db, db.cursor() as cur,driver.session(database='neo4j') as s:
        cur.execute(f"""SELECT (SELECT count(*) FROM v_{graph}),
                         (SELECT count(*) FROM e_{graph}),
                         (SELECT count(*) FROM v_{graph} WHERE label_id<>1 OR pgadj_props->>'property' IS NOT NULL),
                         (SELECT count(*) FROM e_{graph} WHERE type_id<>1)""")
        pg=cur.fetchone()
        neo=tuple(s.run(q).single()[0] for q in (
            'MATCH (n) RETURN count(n)','MATCH ()-[r]->() RETURN count(r)',
            'MATCH (n) WHERE NOT n:User OR n.property IS NOT NULL RETURN count(n)',
            'MATCH ()-[r]->() WHERE type(r)<>"Friend" RETURN count(r)'))
        if pg!=neo or pg!=(meta['vertices'],meta['edges'],0,0):
            raise ValueError(f'Pokec reset failed {pg}, {neo}')


def after_write(meta,cfg,driver,case,validate):
    """Check committed effects before restoring the original graph."""
    quick=case.suite=='pokec' and cfg['isolation']=='graph' and meta['pokec_undo']
    result=verify_graph(meta,driver,case,delta=quick) if validate else None
    if quick:
        undo_pokec(meta,cfg,driver)
        return result
    # Rebuild mode and suites with arbitrary deletions use a fresh import.
    import random
    from catalog import generator
    reset(driver)
    drop_graph(meta)
    random.seed(cfg['seed'])
    obj=generator(case,cfg)
    random.seed(cfg['seed'])
    fresh=stage(case,obj,cfg,meta['graph'],driver)
    if fresh['sha256']!=meta['sha256']:
        raise ValueError('Graph changed between windows')
    return result
