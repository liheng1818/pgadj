"""Short PG18 concurrency checks. Use a fresh disposable PGDATABASE, psycopg2 and a superuser."""
import json
import time
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier

import psycopg2

assert __debug__, "assertions must be enabled"


def connect(auto=True):
    db = psycopg2.connect("")
    db.autocommit = True
    with db.cursor() as cur:
        cur.execute("LOAD 'pgadj'; SET lock_timeout='2500ms'; SET statement_timeout='8s'")
    db.autocommit = auto
    return db


def sql(db, query, args=None):
    with db.cursor() as cur:
        cur.execute(query, args)
        return cur.fetchall() if cur.description else []


def cy(db, query, **params):
    return sql(db, "SELECT * FROM pgadj.cypher('cw',%s,%s::jsonb) AS t(v bigint)",
               (query, json.dumps(params)))


def one(db, query, **params):
    [(value,)] = cy(db, query, **params)
    return value


def expect_error(db, state, query, *params):
    try:
        sql(db, query, *params)
    except psycopg2.Error as exc:
        assert exc.pgcode == state, (state, exc.pgcode, str(exc))
        return
    raise AssertionError("expected PostgreSQL error " + state)


def held_by(db):
    return sql(db, """SELECT mode FROM pg_locks WHERE pid=pg_backend_pid()
                        AND locktype='advisory' AND classid=1415009 AND objsubid=2 AND granted""")


def verify(db, vertices):
    for vid in vertices:
        for direction, owner, other in [('OUT', 'src', 'dst'), ('IN', 'dst', 'src')]:
            got = sql(db, "SELECT eid,neighbor,visible_tid FROM pgadj.expand('cw',%s,%s) ORDER BY eid",
                      (vid, direction))
            want = sql(db, f"SELECT eid,{other},ctid FROM cw_e WHERE {owner}=%s ORDER BY eid", (vid,))
            assert got == want, (vid, direction, len(got), len(want), list(set(got) ^ set(want))[:4])


SETUP = """
CREATE EXTENSION pgadj;
CREATE TABLE cw_v(vid bigint PRIMARY KEY,label_id int NOT NULL,kid bigint UNIQUE,score bigint);
CREATE TABLE cw_e(eid bigint PRIMARY KEY,src bigint NOT NULL,dst bigint NOT NULL,
                  type_id int NOT NULL,ts bigint,pgadj_props jsonb);
INSERT INTO cw_v SELECT i,1,i,0 FROM generate_series(1,2400) i;
INSERT INTO cw_e SELECT i,51,100+i,1,7 FROM generate_series(1,900) i;
INSERT INTO cw_e SELECT 900+i,52,1100+i,1,7 FROM generate_series(1,900) i;
SELECT pgadj._build('cw','cw_v'::regclass,'cw_e'::regclass,NULL,'C32',1,'ts',NULL,'{}',5000);
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
 VALUES ('cw','V','{1}','kid','{kid,score}','{kid,score}');
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
 VALUES ('cw','R',1,'V','V','ts','ts');
"""
PAIR = 'MATCH (a:V {kid:$s}),(b:V {kid:$t}) '
CREATE = PAIR + 'CREATE (a)-[r:R {ts:1}]->(b) RETURN id(r)'
MERGE = PAIR + 'MERGE (a)-[r:R]->(b) SET r.ts=$ts RETURN id(r)'
UPSERT = ('MATCH (a:V {kid:$s}) MERGE (b:V {kid:$t}) '
          'MERGE (a)-[r:R]->(b) SET r.ts=$ts,r.vis=1,r.ver=42,r.data64="x" RETURN id(r)')
EDGE = 'MATCH (a:V {kid:$s})-[r:R]->(b:V {kid:$t}) '
DELETE = EDGE + 'WITH r,id(r) AS k DELETE r RETURN k'
DROP_NODE = 'MATCH (a:V {kid:$s}) WITH a,a.kid AS k DELETE a RETURN k'
NEW_NODE = 'CREATE (a:V {kid:$s}) RETURN id(a)'


def overlap(a, b, obs, pool, left, right, block, rollback=False):
    """T1 stays open until T2 finishes or the observer proves actual blocking."""
    result = left(a)
    assert held_by(a) == [('ShareLock',)], held_by(a)
    future = pool.submit(right, b)
    try:
        if block:
            deadline = time.monotonic() + 1.8
            while time.monotonic() < deadline and not future.done():
                if sql(obs, 'SELECT %s=ANY(pg_blocking_pids(%s))',
                       (a.get_backend_pid(), b.get_backend_pid()))[0][0]:
                    break
                time.sleep(.005)
            else:
                if future.done():
                    raise AssertionError(('expected a lock wait', future.result()))
                raise AssertionError('no blocker found')
        else:
            future.result(timeout=2)
            assert held_by(b) == [('ShareLock',)], held_by(b)
    finally:
        if rollback:
            a.rollback()
        else:
            a.commit()
    second = future.result(timeout=4)
    b.commit()
    return result, second


def write(q, s, t=0, ts=7):
    return lambda db: one(db, q, s=s, t=t, ts=ts)


def main():
    obs = connect()
    assert not sql(obs, "SELECT 1 FROM pg_extension WHERE extname='pgadj'"), 'use a new test database'
    sql(obs, SETUP)
    a, b = connect(False), connect(False)
    with ThreadPoolExecutor(2) as pool:
        def pair(x, y, block=False, rollback=False):
            return overlap(a, b, obs, pool, x, y, block, rollback)

        new1, new2 = pair(write(NEW_NODE, 6001), write(NEW_NODE, 6002))
        assert new1 != new2 and min(new1, new2) > 2400
        print('PASS disjoint CREATE vertex and concurrent VID reservation')
        x, y = pair(write(CREATE, 1, 2), write(CREATE, 3, 4))
        assert x != y and min(x, y) > 1800
        assert pair(write(UPSERT, 1, 2), write(UPSERT, 3, 4)) == (x, y)
        ids = pair(write(UPSERT, 5, 6), write(UPSERT, 7, 8))
        assert len({x, y, *ids}) == 4
        print('PASS disjoint CREATE and nested MERGE, both hit and miss, no graph X')
        i, j = pair(write(UPSERT, 9, 10, 1), write(UPSERT, 9, 10, 2), True)
        assert i == j and sql(obs, 'SELECT eid,ts FROM cw_e WHERE src=9 AND dst=10') == [(i, 2)]
        print('PASS competing missing MERGE rechecks the winner and creates one edge')
        i, j = pair(write(MERGE, 11, 12), write(MERGE, 11, 12), True, True)
        assert i != j and sql(obs, 'SELECT eid FROM cw_e WHERE src=11 AND dst=12') == [(j,)]
        print('PASS abort leaves no phantom edge, ID not recycled')
        assert pair(write(DELETE, 1, 2), write(DELETE, 3, 4)) == (x, y)
        assert pair(write(DROP_NODE, 6001), write(DROP_NODE, 6002)) == (6001, 6002)
        print('PASS disjoint physical edge and isolated vertex deletes')
        try:
            pair(write(CREATE, 13, 14), write(DROP_NODE, 13), True)
        except psycopg2.errors.ForeignKeyViolation:
            b.rollback()
        else:
            raise AssertionError('deleted a vertex with a new relationship')
        assert sql(obs, 'SELECT kid FROM cw_v WHERE vid=13') == [(13,)]
        print('PASS DELETE vertex waits for concurrent CREATE and rejects dangling edge')
        pair(write(CREATE, 15, 16), write(CREATE, 16, 15), True)
        i, j = pair(write(MERGE, 17, 17), write(MERGE, 17, 17), True)
        assert i == j
        one(obs, CREATE, s=15, t=16)
        assert len(cy(obs, MERGE, s=15, t=16, ts=7)) == 2
        print('PASS reverse direction, self-loop, parallel CREATE and multi-match fallback')
        verify(obs, range(1, 18))
        sql(obs, "CREATE TEMP TABLE explicit_edges (LIKE cw_e); INSERT INTO explicit_edges VALUES (50001,20,21,1,11)")
        sql(obs, "SELECT pgadj.mutate('cw','einsert',NULL,NULL,NULL,'explicit_edges')")
        assert one(obs, CREATE, s=21, t=22) > 50001
        print('PASS staged explicit EID advances sequence')
        verify(obs, [20,21,22])
        print('PASS heap and both adjacency directions including visible TIDs')
        counter = ('MATCH (n:V {kid:$s}) SET n.score=n.score+1 WITH n.score AS k '
                   'CREATE (a:V {kid:7000+k}) RETURN a.kid')
        assert pair(write(counter, 24), write(counter, 24), True) == (7001, 7002)
        print('PASS counter SET + WITH + CREATE rechecks the locked row')
        assert pair(write(UPSERT, 5, 6),
                    lambda db: cy(db, DROP_NODE, s=99001))[1] == []
        print('PASS no-op delete does not wait for unrelated graph writes')
        assert all(sql(obs, "SELECT pgadj.node('cw',%s)", (h,))[0][0]['dense'][0]
                   for h in [51, 52])
        pair(write(MERGE, 51, 101, 31), write(MERGE, 52, 1101, 32))
        pair(write(CREATE, 51, 2101), write(CREATE, 52, 2102))
        verify(obs, [51, 52, 101, 1101, 2101, 2102])
        print('PASS independent Dense edits and inserts, both directions')
        try:
            pair(write(DROP_NODE, 25), write(CREATE, 25, 26), True)
        except psycopg2.errors.SerializationFailure:
            b.rollback()
        else:
            raise AssertionError('stale endpoint was not rejected')
        assert sql(obs, 'SELECT count(*) FROM cw_e WHERE src=25 OR dst=25') == [(0,)]
        print('PASS deleted endpoint is rejected with SQLSTATE 40001')
        # A bare MERGE of a missing endpoint cannot be resolved by locking
        # a vertex row. Do not wait indefinitely trying to promote two readers.
        one(a, MERGE, s=5, t=6, ts=8)
        try:
            one(b, UPSERT, s=30, t=8001, ts=1)
        except psycopg2.errors.SerializationFailure:
            b.rollback()
        else:
            raise AssertionError('missing endpoint did not request a safe retry')
        a.commit()
        assert not sql(obs, 'SELECT vid FROM cw_v WHERE kid=8001')
        fresh = one(obs, UPSERT, s=30, t=8001, ts=2)
        assert one(obs, UPSERT, s=30, t=8001, ts=3) == fresh
        print('PASS missing endpoint safely retries before DML, fallback creates exactly once')
        # A repeated read of a relationship property must see the winner's update.
        increment = PAIR + 'MERGE (a)-[r:R]->(b) SET r.ts=r.ts+1 RETURN r.ts'
        assert pair(write(increment, 5, 6), write(increment, 5, 6), True) == (9,10)
        print('PASS contended MERGE increment does not lose an update')
        pair(write(MERGE, 7, 8), write('MATCH (n:V {kid:$s}) SET n.score=9 RETURN n.score', 31))
        print('PASS unrelated SET progresses while a MERGE transaction remains open')
        oid, = sql(obs, "SELECT generation FROM pgadj.registry WHERE name='cw'")[0]
        assert sql(obs, 'SELECT count(*) FROM pg_trigger WHERE tgname=\'pgadj_frozen\' '
                        'AND tgenabled=\'A\' AND tgtype=62 AND '
                        'tgrelid IN (\'cw_v\'::regclass,\'cw_e\'::regclass)') == [(2,)]
        sql(a, "UPDATE pgadj.registry SET signature='wrong' WHERE name='cw'")
        expect_error(a, '55000', "SELECT * FROM pgadj.cypher('cw',%s) AS t(v bigint)",
                     ("MATCH (a:V {kid:27}) SET a.score=3 RETURN a.score",))
        a.rollback()
        assert one(obs, 'MATCH (a:V {kid:27}) RETURN a.score') == 0
        print('PASS corrupt binding refused without modifying the vertex')
    a.close()
    b.close()

    # Short coordinated burst only. Mix inserts and updates while ANALYZE
    # causes relcache invalidations. Neither timing nor throughput is scored.
    workers = 16
    start = Barrier(workers+1, timeout=8)
    def burst(j):
        db = connect()
        try:
            start.wait()
            result = []
            for k in range(8):
                t = 2200 + j*4 + k%4
                value = one(db, UPSERT, s=60+j, t=t, ts=k)
                result.append(value)
            return result
        finally:
            db.close()

    with ThreadPoolExecutor(workers) as pool:
        futures = [pool.submit(burst, j) for j in range(workers)]
        start.wait()
        for _ in range(5):
            sql(obs, "ANALYZE cw_v; ANALYZE cw_e")
        ids = [f.result(timeout=10) for f in futures]
    assert all(row[:4] == row[4:] for row in ids)
    assert len(set(value for row in ids for value in row)) == 64
    assert sql(obs, 'SELECT count(*) FROM cw_e WHERE src BETWEEN 60 AND 75 AND ts BETWEEN 4 AND 7') == [(64,)]
    verify(obs, list(range(60, 76))+list(range(2200, 2264)))
    print('PASS 16 concurrent sessions, 128 MERGE calls with ANALYZE, 64 distinct EIDs')
    # Concurrent inserts at two Dense hubs grow their pools and update copied paths.
    gate = Barrier(2, timeout=5)
    def dense(hub, start):
        db = connect()
        try:
            for k in range(12):
                gate.wait()
                one(db, CREATE, s=hub, t=start+k)
        finally:
            db.close()
    with ThreadPoolExecutor(2) as pool:
        futures = [pool.submit(dense, 51, 2001), pool.submit(dense, 52, 2031)]
        for f in futures:
            f.result(timeout=15)
    verify(obs, [51,52]+list(range(2001,2013))+list(range(2031,2043)))
    print('PASS parallel Dense pool writes, 24 committed, adjacency equals heap')
    assert sql(obs, "SELECT count(*) FROM cw_e e LEFT JOIN cw_v a ON a.vid=e.src "
                    "LEFT JOIN cw_v b ON b.vid=e.dst WHERE a.vid IS NULL OR b.vid IS NULL") == [(0,)]
    sql(obs, "SELECT pgadj.drop_graph_index('cw')")
    assert sql(obs, 'SELECT to_regclass(%s),to_regclass(%s)',
               (f'pgadj.vid_{oid}', f'pgadj.eid_{oid}')) == [(None,None)]
    print('PASS no dangling edges and graph drop removes both sequences')
    obs.close()


if __name__ == '__main__':
    main()
