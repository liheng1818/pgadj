"""Run on an empty PostgreSQL 18 database. Compare physical writes, not timing."""
import json

from structural_concurrency import PAIR, SETUP, connect, cy, one, sql, verify


EC = PAIR + 'CREATE (a)-[r:R]->(b) SET r.ts=$ts RETURN r.ts'
INLINE = PAIR + 'CREATE (a)-[r:R {ts:$ts}]->(b) RETURN r.ts'
PARAMS = dict(s=1, t=2, ts=123)
# Both endpoints already have out-of-line adjacency.
RXD_SETUP = SETUP.replace("SELECT pgadj._build", """
INSERT INTO cw_e SELECT 1800+10*(i-1)+j,i,i+2000+j,1,42
  FROM generate_series(1,40) i, generate_series(1,10) j;
SELECT pgadj._build""")


def writes(query):
    db = connect(auto=False)
    try:
        [(plan,)] = sql(db, """EXPLAIN (ANALYZE, TIMING OFF, FORMAT JSON)
            SELECT * FROM pgadj.cypher('cw',%s,%s::jsonb) AS t(v bigint)""",
                        (query, json.dumps(PARAMS)))
        changes = dict((name, (ins, upd)) for name, ins, upd in sql(db, """
            SELECT relname,n_tup_ins,n_tup_upd FROM pg_stat_xact_user_tables
            WHERE relid IN ('cw_e'::regclass,'pgadj.retired_aux'::regclass)"""))
        return plan[0]['Plan']['Heap write batches'], changes['cw_e'], changes['retired_aux'][0]
    finally:
        db.rollback()
        db.close()


def main():
    db = connect()
    try:
        sql(db, RXD_SETUP)
        assert writes(EC) == writes(INLINE) == (1, (1, 0), 2)
        assert writes(EC.replace('$ts', '17')) == (1, (1, 0), 2)
        # Do not evaluate dependent expressions before the edge exists.
        assert writes(EC.replace('$ts', 'id(r)')) == (2, (1, 1), 4)
        assert writes(EC.replace('r.ts=$ts', 'r += {ts:$ts}')) == (2, (1, 1), 4)
        assert sql(db, "SELECT count(*) FROM cw_e WHERE src=1 AND dst=2") == [(0,)]
        verify(db, [1, 2])
        assert one(db, EC, **PARAMS) == 123
        assert sql(db, 'SELECT ts,pgadj_props FROM cw_e WHERE src=1 AND dst=2') == [(123, None)]
        assert one(db, EC, s=1, t=1, ts=0) == 0
        assert cy(db, EC, s=1, t=99999, ts=9) == []
        assert cy(db, EC, s=2, t=1, ts=None) == [(None,)]
        assert sql(db, """SELECT edges_created,properties_set FROM
            pgadj.cypher_write('cw',%s,%s::jsonb)""", (EC, json.dumps(PARAMS))) == [(1, 1)]
        verify(db, [1, 2])
        print('PASS edge CREATE/SET, one insert, two retirements, fallback, rollback and summary')
    finally:
        db.close()


if __name__ == '__main__':
    main()
