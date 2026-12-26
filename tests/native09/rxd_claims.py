"""Run against an empty test DB. A locked prefix must not force RXD growth."""
from edge_create import EC, RXD_SETUP
from rxd_reuse import change, RETIRED
from structural_concurrency import connect, one, sql, verify


def seed(db, reader):
    sql(db, RXD_SETUP)
    reader.set_session(isolation_level='REPEATABLE READ', readonly=True)
    sql(reader, 'SELECT count(*) FROM cw_e')
    for a in range(1, 41, 2):
        one(db, EC, s=a, t=a+1, ts=1)
    for v in range(2, 9):
        for a in range(1, 41, 2):
            change(db, a, v)
    reader.commit()
    reader.set_session(isolation_level='READ COMMITTED', readonly=False)


def main():
    db, blocker, writer = connect(), connect(False), connect(False)
    try:
        seed(db, blocker)
        before = set(sql(db, RETIRED))
        locked = sql(blocker, """SELECT block,cell,retired::text AS xid FROM pgadj.retired_aux
            WHERE width=(SELECT width FROM pgadj.retired_aux GROUP BY width
                         ORDER BY count(*) DESC LIMIT 1)
            ORDER BY retired,block,cell LIMIT 64 FOR UPDATE""")
        assert len(locked) == 64
        change(writer, 1, 33)
        removed = before - set(sql(writer, RETIRED))
        assert len(removed) == 2 and removed.isdisjoint(locked), removed
        writer.commit()
        blocker.rollback()
        verify(db, range(1, 41))
        print('PASS claimed two slots beyond a locked prefix of 64, no duplicate ownership')
    finally:
        for conn in (db, blocker, writer):
            conn.close()


if __name__ == '__main__':
    main()
