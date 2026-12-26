"""Cross-transaction RXD hints must confer no rights over a retired slot."""
from edge_create import EC, RXD_SETUP
from structural_concurrency import EDGE, connect, one, sql, verify

UPDATE = EDGE + 'SET r.ts=$ts RETURN r.ts'
READ = EDGE + 'RETURN r.ts'
RETIRED = 'SELECT block,cell,retired::text FROM pgadj.retired_aux ORDER BY 1,2'


def change(db, a, v):
    assert one(db, UPDATE, s=a, t=a+1, ts=v) == v


def main():
    init, reader, writer, other = connect(), connect(False), connect(False), connect(False)
    try:
        sql(init, RXD_SETUP)
        reader.set_session(isolation_level='REPEATABLE READ', readonly=True)
        sql(reader, 'SELECT count(*) FROM cw_e')
        for a in range(1, 41, 2):
            assert one(init, EC, s=a, t=a+1, ts=1) == 1
            change(init, a, 2)
        # The snapshot prevents recycling either round of detached slots.
        assert len(sql(init, RETIRED)) == 80
        reader.commit()
        before = sql(init, RETIRED)
        change(writer, 1, 3)
        removed = set(before) - set(sql(writer, RETIRED))
        assert len(removed) == 2
        # Cached candidates are not reserved. Only two rows were claimed.
        assert len(sql(other, 'SELECT 1 FROM pgadj.retired_aux FOR UPDATE SKIP LOCKED')) == 78
        other.rollback()
        writer.rollback()
        assert sql(init, RETIRED) == before
        assert one(init, READ, s=1, t=2) == 2
        print('PASS transactional claims leave unused candidates free and rollback restores claims')

        # A different session may own all hints. A miss must fall back
        # without blocking, deleting a locked row or altering the old route.
        assert len(sql(other, 'SELECT 1 FROM pgadj.retired_aux FOR UPDATE')) == 80
        change(writer, 1, 4)
        assert set(before) <= set(sql(writer, RETIRED))
        writer.commit()
        other.rollback()
        assert one(reader, READ, s=1, t=2) == 4
        held = set(sql(init, RETIRED))
        for i in range(24):
            change(init, 3, 10+i)
        # Some of the writer's physical hints are now stale. Keep the
        # old snapshot while the queue is vacuumed and written again.
        sql(init, 'VACUUM (INDEX_CLEANUP ON) pgadj.retired_aux')
        assert len(held - set(sql(init, RETIRED))) >= 20
        change(writer, 1, 5)
        writer.commit()
        assert one(reader, READ, s=1, t=2) == 4
        assert one(init, READ, s=1, t=2) == 5
        verify(reader, range(1, 41))
        reader.commit()
        for i in range(40):
            change(writer, 1, 100+i)
            writer.commit()
        verify(init, range(1, 41))
        assert len(sql(init, RETIRED)) < 120
        print('PASS locked and stale hints, VACUUM, snapshot safety and subsequent reuse')
    finally:
        for conn in (init, reader, writer, other):
            conn.close()


if __name__ == '__main__':
    main()
