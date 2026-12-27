"""P1-0, private EdgeRef Pokec Small database. No benchmark templates."""
from collections import Counter

from test_db import DB, require


def enable(db):
    for _ in range(2):
        require(db.one("SELECT pgadj_p0.enable_graph_expand()") == 't', 'registration failed')


def plan(db, sql):
    return '\n'.join(r[0] for r in db.query('EXPLAIN ANALYZE ' + sql))


def compare(db, sql, *, ordered=False, operators=()):
    actual_plan = plan(db, sql)
    require(actual_plan.count('pgadj.GraphExpand ') == sql.count('pgadj_p0.graph_expand(')
            and 'Function Scan on graph_expand' not in actual_plan, actual_plan)
    for operator in operators:
        require(operator in actual_plan, actual_plan)
    expected = db.query(sql.replace('pgadj_p0.graph_expand(', 'pgadj_p0.neighbors('))
    actual = db.query(sql)
    require(actual == expected if ordered else Counter(actual) == Counter(expected),
            f'GraphExpand changed results for {sql} ({len(actual)} vs {len(expected)})')
    return actual_plan, actual


def check(db):
    x = int(db.one('SELECT x1ref FROM pgadj_p0.person WHERE id=8552'))
    sql = f'SELECT * FROM pgadj_p0.graph_expand({x},-1,1)'
    require('Function Scan on graph_expand' in plan(db, sql), 'start in a fresh backend')
    enable(db)
    require('Function Scan on neighbors' in plan(db, sql.replace('graph_expand', 'neighbors')),
            'unrelated SRF intercepted')
    _, rows = compare(db, sql)
    require(len(rows) > 1, 'expected outgoing arcs')
    peer, _, typ, _ = map(int, rows[0])
    for args in [str(x), f'{x},-1,-1', f'{x},{typ},1,{peer}', f'{x},-1,0,0,0',
                 f'{x},-1,1,0,1', 'NULL::bigint']:
        compare(db, f'SELECT * FROM pgadj_p0.graph_expand({args})')
    compare(db, f'SELECT eid FROM pgadj_p0.graph_expand({x}) WHERE rel_type={typ}')
    print('PASS registration, scoped hook, constant seeds and filters')


if __name__ == '__main__':
    with DB() as connection:
        check(connection)
