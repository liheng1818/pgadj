"""Allocator counters on PG18. Connect to a new disposable test database."""
from pathlib import Path

from edge_create import EC, RXD_SETUP
from structural_concurrency import connect, one, sql
from rxd_reuse import change

STATS = Path(__file__).with_name("rxd_stats.sql").read_text()
READ_STATS = """SELECT sum(requests),sum(retired),sum(reused),
    sum(bitmap_allocations+extensions),sum(cached_claims+direct_claims-exhausted),
    sum(horizon_rejects),sum(inspected)
    FROM pg_temp.rxd_stats() s JOIN pgadj.registry g USING (rxd,generation) WHERE g.name='cw'"""


def main():
    db, reader = connect(), connect(False)
    try:
        sql(db, RXD_SETUP)
        sql(db, STATS)
        sql(db, 'SET pgadj.rxd_diagnostics=on')
        reader.set_session(isolation_level='REPEATABLE READ', readonly=True)
        sql(reader, 'SELECT count(*) FROM cw_e')
        one(db, EC, s=1, t=2, ts=33)
        for i in range(6):
            change(db, 1, i)
        reader.commit()
        for i in range(10):
            change(db, 1, i)
        [(requests, retired, reused, fresh, claimed, unsafe, probes)] = sql(db, READ_STATS)
        assert requests == retired == 34
        assert requests == reused + fresh and reused == claimed and reused > 0
        assert probes >= unsafe > 0
        print('PASS accounting by width, pinned snapshot diagnostics and reuse', reused, fresh)
    finally:
        db.close()
        reader.close()


if __name__ == '__main__':
    main()
