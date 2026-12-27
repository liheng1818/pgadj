"""Show real movers can hold disjoint shards on a common endpoint uncommitted."""
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

from cypher import cypher
from hot_shards import assert_locks
from migration_races import wait_for_locks
from p40 import Session, graph, profile, report, require
from p40_correctness import grow


def wave(monitor, incoming, writers, pool):
    monitor.query("SELECT pgadj_p0.create_person(1,'V',8)")
    monitor.query("SELECT pgadj_p0.create_person(i,'V') FROM generate_series(2,131) i")
    def ends(k):
        return (k,1) if incoming else (1,k)
    for k in range(2,132):
        monitor.expect('EC',*ends(k),[k],k)
    owner = int(monitor.one('SELECT x1ref FROM pgadj_p0.person WHERE kid=1'))
    grouped = defaultdict(list)
    for k, ref in monitor.query(f'SELECT e.ts,pgadj_p0.dense_route({owner},7,n.eid) '
                               f'FROM pgadj_p0.neighbors({owner},7,0,0) n JOIN pgadj_p0.edge e '
                               'ON pgadj_p0.edge_tid(n.eid)=e.ctid'):
        grouped[int(ref)].append(int(k))
    require(len(grouped)==8 and min(grouped)>0, 'need eight physical shards')
    pids = [int(w.one('SELECT pg_backend_pid()')) for w in writers]
    require(len(set(pids))==8, 'not independent sessions')
    monitor.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    before = graph(monitor)
    tasks = []
    for w, keys in zip(writers,grouped.values()):
        w.query('BEGIN')
        k = keys[0]
        tasks.append(pool.submit(grow,w,'B',*ends(k),k,100+k))
    try:
        for t in tasks:
            old, new = t.result(timeout=12)
            require(old!=new, 'no movement')
        assert_locks(monitor,pids,[owner],set(zip(pids,grouped)))
        require(graph(monitor)==before, 'uncommitted movement visible')
    except Exception:
        for w,t in zip(writers,tasks):
            if t.done():
                w.query('ROLLBACK')
        raise
    for i,w in enumerate(writers):
        w.query('COMMIT' if i%2 else 'ROLLBACK')
    require(graph(monitor)==before, 'old snapshot changed')
    monitor.query('COMMIT')
    expected = {keys[0] for i,keys in enumerate(grouped.values()) if i%2}
    require({int(k) for k, in monitor.query('SELECT ts FROM pgadj_p0.edge WHERE payload IS NOT NULL')}
            ==expected, 'wrong committed payloads')
    monitor.verify([(*ends(k),k) for k in range(2,132)])

    # Different pairs on the same shard must still serialize. The second
    # writer must read the first one's new image after the lock wait.
    a,b = max(grouped.values(), key=len)[1:3]
    w,v = writers[:2]
    w.query('BEGIN')
    grow(w,'B',*ends(a),a,200+a)
    v.query('BEGIN')
    job = pool.submit(grow,v,'B',*ends(b),b,200+b)
    try:
        wait_for_locks(monitor,[pids[1]],[job])
    finally:
        w.query('COMMIT')
    job.result(timeout=12)
    v.query('COMMIT')
    monitor.verify([(*ends(k),k) for k in range(2,132)])
    cypher(monitor,'MATCH (v:V {kid:1}) DETACH DELETE v')
    require(not graph(monitor)[1], 'dangling moved edge after detach')
    monitor.clear_fixture()
    report(incoming=incoming, simultaneous=8, rollback=4, same_shard_wait=True, detach=True)


if __name__=='__main__':
    with ExitStack() as stack:
        db = stack.enter_context(Session())
        db.check_empty()
        require(profile(db)=='B','EdgeRef database required')
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        writers = [stack.enter_context(Session()) for _ in range(8)]
        for w in writers:
            w.query('SET statement_timeout=15000')
        with ThreadPoolExecutor(max_workers=8) as pool:
            for incoming in (False, True):
                wave(db,incoming,writers,pool)
        db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
        report(result='PASS')
