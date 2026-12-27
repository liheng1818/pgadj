"""P1-0-7. Only run in an exclusive, disposable EdgeRef Pokec Small database."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier

from graph_plan import enable, plan, prepare, prepared, ref
from test_db import DB, require

CREATE = """SELECT * FROM pgadj.cypher('lb',
    'MATCH (a:User {kid:8552}),(b:User {kid:2}) CREATE (a)-[r:R]->(b) SET r.ts=99 RETURN r.ts',
    '{}'::jsonb) AS t(v bigint)"""
DELETE = """SELECT * FROM pgadj.cypher('lb',
    'MATCH (a:User {kid:8552})-[r:R]->(b:User {kid:2}) WITH r,r.ts AS old DELETE r RETURN old',
    '{}'::jsonb) AS t(v bigint)"""


def readers():
    gate = Barrier(4, timeout=30)

    def run(i):
        with DB() as db:
            gate.wait()
            enable(db)
            gate.wait()
            prepared(db, i)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(run, range(4)))
    print('PASS four concurrent connections using independent prepared plans')


def pair(db):
    a, b = ref(db, 8552), ref(db, 2)
    require(db.one(f'SELECT count(*) FROM pgadj_p0.edge WHERE src={a} AND dst={b} '
                   'AND rel_type=7') == '0', 'test pair already has an R relationship')
    return a, b


def cursor_snapshot(db):
    # READ COMMITTED writes. The earlier cursor must keep its own snapshot
    # even when it opens the second seed *after* the mutation.
    a, b = pair(db)
    start = ref(db, 1)
    before = db.query(f'SELECT neighbor,edge_ref FROM pgadj_p0.neighbors({a})')
    sql = f"""SELECT s.x,n.neighbor,n.edge_ref FROM (VALUES ({start}::bigint),({a}::bigint)) s(x)
              CROSS JOIN pgadj_p0.graph_expand(s.x) n"""
    require('pgadj.GraphExpand ' in plan(db, sql), 'cursor path missing')
    db.query('BEGIN ISOLATION LEVEL READ COMMITTED')
    try:
        db.query('DECLARE old_scan NO SCROLL CURSOR FOR ' + sql)
        require(db.query('FETCH 1 FROM old_scan')[0][0] == str(start), 'expected first seed')
        require(db.one(CREATE) == '99', 'failed to create test edge')
        require(db.one(f'SELECT count(*) FROM pgadj_p0.graph_expand({a},7,1,{b})') == '1',
                'new statement missed its own write')
        old = [(peer, edge) for seed, peer, edge in db.query('FETCH ALL FROM old_scan')
               if seed == str(a)]
        require(Counter(old) == Counter(before), 'cursor saw a future write')
        db.query('CLOSE old_scan')
    finally:
        db.query('ROLLBACK')
    after = db.query(f'SELECT neighbor,edge_ref FROM pgadj_p0.graph_expand({a})')
    require(Counter(before) == Counter(after), 'rollback changed the adjacency')
    pair(db)
    print('PASS old cursor, new command and rollback')


def committed():
    with DB() as reader, DB() as writer:
        enable(reader)
        a, b = pair(reader)
        args = f'({a},7,1,{b},-1)'
        sql = 'EXECUTE pgadj_exp' + args
        # A session that did not opt in must still get the fallback.
        plain = plan(writer, 'SELECT * FROM pgadj_p0.graph_expand' + args)
        require('Function Scan on graph_expand' in plain, plain)
        enable(writer)
        prepare(reader)
        require('pgadj.GraphExpand ' in plan(reader, sql), 'prepared path missing')
        reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        inserted, reading = False, True
        try:
            require(not reader.query(sql), 'unexpected starting edge')
            writer.query('BEGIN ISOLATION LEVEL READ COMMITTED')
            require(writer.one(CREATE) == '99', 'insert failed')
            require(not reader.query(sql), 'dirty read')
            writer.query('COMMIT')
            inserted = True
            require(not reader.query(sql), 'old snapshot saw committed insert')
            reader.query('COMMIT')
            reading = False
            fresh = reader.query(sql)
            require(len(fresh) == 1 and fresh[0][0] == str(b), 'cached plan reused old snapshot')
            reverse = reader.query(f'EXECUTE pgadj_exp({b},7,-1,{a},-1)')
            require(len(reverse) == 1 and reverse[0][1] == fresh[0][1], 'reverse EdgeRef')
        finally:
            if reading:
                reader.query('ROLLBACK')
            if inserted:
                writer.query('BEGIN ISOLATION LEVEL READ COMMITTED')
                require(writer.one(DELETE) == '99', 'cleanup failed')
                writer.query('COMMIT')
            else:
                writer.query('ROLLBACK')
        require(not reader.query(sql), 'stale edge after delete')
        pair(reader)
    print('PASS session opt-in, committed snapshot isolation and fresh-plan visibility')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disposable', action='store_true', required=True,
                        help='exclusive test DB, permits create, rollback and committed delete')
    parser.parse_args()
    readers()
    with DB() as connection:
        enable(connection)
        cursor_snapshot(connection)
    committed()
