"""Exercise EdgeRef on a fresh private database."""
from concurrent.futures import ThreadPoolExecutor
import threading
import time

from p40 import Session, graph, require, profile, report, wait_for_locks


def addr(db):
    return {v: tid for v, tid in db.query('SELECT ts,ctid FROM pgadj_p0.edge')}


def grow(db, s, d, ts, salt):
    """Use a real Cypher SET, including all matching and both physical retargets."""
    import random
    def location():
        return db.query("SELECT e.ctid FROM pgadj_p0.edge e JOIN pgadj_p0.person a ON e.src=a.x1ref "
                        "JOIN pgadj_p0.person b ON e.dst=b.x1ref "
                        f"WHERE a.kid={s} AND b.kid={d} AND e.ts={ts} AND e.rel_type=7")[0][0]
    before=location()
    command = ("MATCH (a:V {kid:$s})-[r:R {ts:$ts}]->(b:V {kid:$d}) "
               "SET r.payload=$payload RETURN r.ts")
    args=dict(s=s,d=d,ts=ts,payload=random.Random(salt).randbytes(3072).hex())
    require(db.fetch_params(command,args)==[(ts,)],'failed physical update')
    return before,location()


def movement(w, r):
    w.nodes(150)
    for k in range(2, 131):
        w.expect('EC', 1, k, [k], k)
    for a,b,v in [(1,2,302),(1,1,301),(140,141,303),(145,146,304)]:
        w.expect('EC', a,b,[v],v)
    require(int(w.one('SELECT count(*) FROM pgadj_p0.dense')) > 0, 'no Dense coverage')
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    initial, positions = graph(r), addr(r)
    w.query('BEGIN')
    old, new = grow(w, 1,2,2,1)
    require(old != new, 'no actual movement on rollback path')
    graph(w)
    require(graph(r)==initial and addr(r)==positions, 'dirty relocation')
    w.query('ROLLBACK')
    require(graph(w)==initial and addr(w)==positions, 'rollback failed')
    moves = []
    for s,d,v in [(1,2,2),(1,1,301),(140,141,303),(1,7,7)]:
        w.query('BEGIN')
        old, new = grow(w,s,d,v,2)
        w.query('COMMIT')
        require(old != new, 'expected real movement')
        moves.append([old,new])
        require(int(w.one(f'SELECT length(payload) FROM pgadj_p0.edge WHERE ts={v}')) == 6144, 'payload')
        graph(w)
    w.expect('EU',1,2,[100,100],100)
    w.expect('ED',145,146,[304])
    w.expect('ER',1,2,[100,100])
    r.expect('ER',1,2,[2,302])
    r.expect('ER',145,146,[304])
    require(r.one('SELECT count(payload) FROM pgadj_p0.edge')=='0', 'old text snapshot changed')
    require(graph(r)==initial and addr(r)==positions, 'old snapshot differs after commit')
    r.query('COMMIT')
    r.expect('ER',145,146,[])
    r.expect('ER',1,2,[100,100])
    r.expect('ED',1,2,[100,100])
    r.expect('ED',1,1,[301])
    r.verify()
    report(test='relocation', moves=moves, rollback=True, snapshot=True, parallel_edges=True, loop=True)
    w.clear_fixture()


def reuse(w, r):
    # Require the same block AND RowPtr, with a different business edge.
    w.nodes(1800)
    for k in range(1,601):
        w.expect('EC', k, k+1, [k], k)
    r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    initial = graph(r)
    retired = {tid:int(v) for v,tid in addr(r).items() if 101 <= int(v) <= 500}
    for k in range(101,501):
        w.expect('ED', k, k+1, [k])
    w.query('VACUUM pgadj_p0.edge')
    for k in range(601,681):
        w.expect('EC', k,k+1,[k],k)
    require(graph(r)==initial, 'old snapshot after vacuum')
    r.expect('ER',101,102,[101])
    held = len(retired.keys() & set(addr(w).values()))
    r.query('COMMIT')
    start = time.monotonic()
    for batch in range(24):
        time.sleep(.4)
        w.query('VACUUM pgadj_p0.edge')
        for k in range(801,1281):
            w.expect('EC', k,k+1,[k],k)
        w.verify()
        matches = [(tid,retired[tid],int(v)) for v,tid in addr(w).items() if tid in retired]
        if matches:
            tid,old,fresh = matches[0]
            w.expect('ED',old,old+1,[])
            w.expect('ER',fresh,fresh+1,[fresh])
            w.expect('EU',fresh,fresh+1,[8000],8000)
            w.expect('ED',fresh,fresh+1,[8000])
            w.verify()
            report(test='reuse', retired=len(retired), reused_while_reading=held,
                   reused=len(matches), tid=tid, former=old, replacement=fresh, batch=batch+1,
                   seconds=round(time.monotonic()-start,2))
            w.clear_fixture()
            return
        for k in range(801,1281):
            w.expect('ED',k,k+1,[k])
    raise RuntimeError('no exact reuse observed')


def endpoint_races(writer, contender):
    """Check both lock orders and both transaction outcomes on a real peer."""
    drop = 'MATCH (v:V {kid:1}) DETACH DELETE v'
    with Session() as monitor, ThreadPoolExecutor(max_workers=1) as pool:
        pid = int(contender.one('SELECT pg_backend_pid()'))
        for remove_first in (True, False):
            for commit in (True, False):
                writer.nodes(2)
                writer.query('BEGIN')
                try:
                    if remove_first:
                        writer.fetch_params(drop, {})
                        job = pool.submit(contender.op, 'EC', s=1, t=2, v=17)
                    else:
                        writer.expect('EC', 1, 2, [17], 17)
                        job = pool.submit(contender.fetch_params, drop, {})
                    wait_for_locks(monitor, [pid], [job])
                finally:
                    writer.query('COMMIT' if commit else 'ROLLBACK')
                survives = remove_first and not commit
                require(job.result(timeout=15) == ([17] if survives else []), 'stale write after wait')
                writer.verify([(1, 2, 17)] if survives else [])
                require(set(graph(writer)[0]) == ({1, 2} if survives else {2}), 'wrong endpoints')
                writer.clear_fixture()
    report(test='delete versus create', orders=2, outcomes=2)


def races(w, r):
    w.nodes(256)
    for k in range(2,131):
        w.expect('EC',1,k,[k],k)
    # A competing UPDATE / DELETE must resolve the new address after waiting.
    waits = 0
    with ThreadPoolExecutor(max_workers=8) as pool:
        for i in range(8):
            k = i+2
            w.query('BEGIN')
            grow(w,1,k,k,i+10)
            action = 'EU' if i%2 else 'ED'
            job = pool.submit(r.op,action,s=1,t=k,v=9000+k)
            try:
                deadline = time.monotonic()+4
                with Session() as monitor:
                    while monitor.one("SELECT count(*) FROM pg_locks WHERE NOT granted AND "
                                      "locktype='advisory'")=='0':
                        require(time.monotonic()<deadline and not job.done(), 'writer did not block')
                        time.sleep(.01)
                waits += 1
            finally:
                w.query('COMMIT' if i%4 < 2 else 'ROLLBACK')
            expected = 9000+k if action=='EU' else k
            require(job.result(timeout=10)==[expected], 'wrong post-wait result')
            r.expect('ER',1,k,[expected] if action=='EU' else [])
            w.verify()
        gate = threading.Barrier(8,timeout=20)
        def worker(i):
            with Session() as db:
                gate.wait()
                for j in range(10):
                    k=140+i*10+j
                    db.expect('EC',1,k,[k],k)
                    db.query('BEGIN')
                    grow(db,1,k,k,200+k)
                    db.query('COMMIT')
                    db.expect('EU',1,k,[k+3000],k+3000)
                    db.expect('ER',1,k,[k+3000])
                    if j%2:
                        db.expect('ED',1,k,[k+3000])
        list(pool.map(worker, range(8)))
    expected = [(1,k,9000+k if k<10 else k) for k in range(2,131) if k>=10 or k%2]
    expected += [(1,k,k+3000) for k in range(140,220,2)]
    w.verify(expected)
    report(test='concurrency', workers=8, blocked=waits, shared_source=1, growths=80,
           expected_edges=len(expected))
    w.clear_fixture()


if __name__ == '__main__':
    with Session() as writer, Session() as reader:
        writer.check_empty()
        profile(writer)
        for query in ('MATCH (a:V {kid:1})-[r:R]->(b:V) RETURN r.eid',
                      'MATCH (a:V {kid:1}),(b:V {kid:2}) CREATE (a)-[r:R {eid:5}]->(b)'):
            try:
                writer.fetch_params(query,{})
            except RuntimeError as ex:
                require('unmapped property' in str(ex) or 'unsupported or repeated' in str(ex),str(ex))
            else:
                raise RuntimeError('physical key exposed to Cypher')
        writer.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        movement(writer,reader)
        endpoint_races(writer,reader)
        races(writer,reader)
        reuse(writer,reader)
        writer.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
        report(result='PASS')
