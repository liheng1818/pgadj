"""RXD allocation under contention. Use a fresh PG18 database and a superuser."""
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier
import time

from edge_create import EC, RXD_SETUP
from structural_concurrency import connect, one, sql, verify


def blocked_claim(obs, pool):
    """Force the first SPI lookup to wait, then inspect the writer's lock set."""
    blocker, writer = connect(False), connect()
    try:
        sql(blocker, "LOCK pgadj.retired_aux IN ACCESS EXCLUSIVE MODE")
        f = pool.submit(one, writer, EC, s=1, t=2, ts=111)
        pid = writer.get_backend_pid()
        deadline = time.monotonic() + 1.8
        while time.monotonic() < deadline:
            if sql(obs, """SELECT 1 FROM pg_locks WHERE pid=%s AND NOT granted
                       AND relation='pgadj.retired_aux'::regclass""", (pid,)):
                break
            time.sleep(.005)
        else:
            raise AssertionError('writer did not reach the retirement table')
        assert not sql(obs, """SELECT 1 FROM pg_locks WHERE pid=%s AND locktype='page'
                     AND page=0 AND relation=(SELECT rxd FROM pgadj.registry WHERE name='cw')
                     AND mode='ExclusiveLock' AND granted""", (pid,))
        blocker.rollback()
        assert f.result(timeout=4) == 111
    finally:
        blocker.close()
        writer.close()


def load(pool, rollback):
    gate = Barrier(16, timeout=8)

    def worker(i):
        db = connect(False)
        try:
            for j in range(20):
                gate.wait()
                value = i*100+j
                assert one(db, EC, s=2*i+1, t=2*i+2, ts=value) == value
                if rollback and j % 4 == 0:
                    db.rollback()
                else:
                    db.commit()
        except BaseException:
            gate.abort()
            raise
        finally:
            db.close()

    futures = [pool.submit(worker, i) for i in range(16)]
    for f in futures:
        f.result(timeout=40)


def main():
    obs, reader = connect(), connect(False)
    try:
        sql(obs, RXD_SETUP)
        with ThreadPoolExecutor(16) as pool:
            blocked_claim(obs, pool)
            print('PASS waiting for retired_aux does not monopolize RXD page zero')
            reader.set_session(isolation_level='REPEATABLE READ', readonly=True)
            count = 'SELECT count(*) FROM cw_e WHERE src<=32 AND dst<=32'
            vertices = range(1, 33)
            assert sql(reader, count) == [(1,)]
            size = "SELECT pg_relation_size(rxd) FROM pgadj.registry WHERE name='cw'"
            before = sql(obs, size)[0][0]
            load(pool, False)
            assert sql(obs, size)[0][0] > before
            assert sql(reader, count) == [(1,)]
            verify(reader, vertices)
            reader.commit()
            assert sql(obs, count) == [(321,)]
            verify(obs, vertices)
            print('PASS concurrent RXD growth, 320 inserts and a pinned reader')
            load(pool, True)
            assert sql(obs, count) == [(561,)]
            verify(obs, vertices)
            print('PASS 16 RXD writers, 240 more commits and 80 aborts, both directions and TIDs')
    finally:
        reader.close()
        obs.close()


if __name__ == '__main__':
    main()
