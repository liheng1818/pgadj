"""Share a backlog across 32 writer sessions and one independent observer."""
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier

from edge_create import EC
from rxd_counters import STATS, READ_STATS
from rxd_reuse import change
from structural_concurrency import SETUP, connect, one, sql, verify

GRAPH = SETUP.replace("SELECT pgadj._build", """
INSERT INTO cw_e SELECT 20000000+100*i+j,100+i,1500+j,1,42
 FROM generate_series(1,64)i,generate_series(1,50)j;
SELECT pgadj._build""")
WORKERS = 32
ROUNDS = 8


def main():
    db, snapshot = connect(), connect(False)
    start = Barrier(WORKERS, timeout=15)

    def write(a):
        w = connect()
        try:
            start.wait()
            for i in range(ROUNDS):
                change(w, a, 100+i)
        finally:
            w.close()

    try:
        sql(db, GRAPH)
        sql(db, STATS)
        snapshot.set_session(isolation_level='REPEATABLE READ', readonly=True)
        sql(snapshot, 'SELECT count(*) FROM cw_e')
        owners = list(range(101, 165, 2))
        for a in owners:
            assert one(db, EC, s=a, t=a+1, ts=1) == 1
        for i in range(5):
            for a in owners:
                change(db, a, i)
        snapshot.commit()
        before = sql(db, READ_STATS)[0]
        with ThreadPoolExecutor(WORKERS) as pool:
            list(pool.map(write, owners))
        after = sql(db, READ_STATS)[0]
        requests, retired, reused, fresh, claimed, _, _ = [x-y for x, y in zip(after, before)]
        assert requests == retired == WORKERS * ROUNDS * 2, (before, after)
        assert reused == claimed and reused + fresh == requests
        assert reused >= requests * 95 // 100, (reused, requests)
        verify(db, range(101, 165))
        assert sql(db, 'SELECT count(*) FROM cw_e WHERE ts=%s', (99+ROUNDS,)) == [(WORKERS,)]
        print('PASS 32 writers, both directions, reuse', reused, '/', requests,
              sql(db, 'SELECT width,requests FROM pg_temp.rxd_stats() WHERE requests>0'))
    finally:
        db.close()
        snapshot.close()


if __name__ == '__main__':
    main()
