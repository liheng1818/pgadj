"""Start with no hints. Exercise EC and retire more than one batch per write."""
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier

from edge_create import EC
from rxd_counters import STATS, READ_STATS
from rxd_distribution import GRAPH, WORKERS
from structural_concurrency import connect, cy, one, sql, verify

ROUNDS = 6
MUTATE = ('MATCH (a:V)-[r:R]->(b:V) WHERE r.ts>=10000 '
          'SET r.ts=$ts RETURN r.ts')


def main():
    db, writer, reader = connect(), connect(False), connect(False)
    start = Barrier(WORKERS, timeout=15)
    owners = list(range(101, 165, 2))
    expected = [(a, a+1, 10000+a*10+i) for a in owners for i in range(ROUNDS)]
    vertices = range(101, 165)
    rows = 'SELECT src,dst,ts FROM cw_e WHERE ts>=10000 ORDER BY 1,2,3'

    def create(a):
        w = connect()
        try:
            start.wait()
            for i in range(ROUNDS):
                value = 10000+a*10+i
                assert one(w, EC, s=a, t=a+1, ts=value) == value
        finally:
            w.close()

    try:
        sql(db, GRAPH)
        sql(db, STATS)
        assert sql(db, 'SELECT count(*) FROM pgadj.retired_aux') == [(0,)]
        with ThreadPoolExecutor(WORKERS) as pool:
            list(pool.map(create, owners))
        assert sql(db, rows) == expected
        verify(db, vertices)
        [(requests, retired, reused, fresh, claimed, _, _)] = sql(db, READ_STATS)
        assert requests == retired == len(expected)*2
        assert requests == reused + fresh and reused == claimed
        print('PASS 32 cold-start EC writers, edges', len(expected), 'reuse', reused, '/', requests)

        reader.set_session(isolation_level='REPEATABLE READ', readonly=True)
        assert sql(reader, rows) == expected
        sql(writer, 'SAVEPOINT before_batch')
        assert cy(writer, MUTATE, ts=20000) == [(20000,)] * len(expected)
        assert sql(writer, """SELECT n_tup_ins FROM pg_stat_xact_user_tables
                 WHERE relid='pgadj.retired_aux'::regclass""") == [(len(vertices),)]
        verify(writer, vertices)
        sql(writer, 'ROLLBACK TO before_batch')
        assert sql(writer, rows) == expected
        verify(writer, vertices)
        assert cy(writer, MUTATE, ts=30000) == [(30000,)] * len(expected)
        writer.commit()
        assert sql(reader, rows) == expected
        verify(reader, vertices)
        reader.commit()
        assert sql(db, rows) == [(a, b, 30000) for a, b, _ in expected]
        verify(db, vertices)
        print('PASS batched retirement, savepoint, pinned reader and committed routes')
    finally:
        for conn in (db, writer, reader):
            conn.close()


if __name__ == '__main__':
    main()
