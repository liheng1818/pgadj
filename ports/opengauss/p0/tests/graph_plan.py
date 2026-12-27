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
    for fallback in [f'SELECT n FROM pgadj_p0.graph_expand({x}) n',
                     f'SELECT n.edge_ref FROM pgadj_p0.graph_expand({x}) n WHERE n IS NOT NULL']:
        require('Function Scan on graph_expand' in plan(db, fallback), 'whole-row fallback')
        require(db.query(fallback) == db.query(fallback.replace('graph_expand', 'neighbors')),
                'whole-row semantics')
    _, rows = compare(db, sql)
    require(len(rows) > 1, 'expected outgoing arcs')
    peer, _, typ, _ = map(int, rows[0])
    for args in [str(x), f'{x},-1,-1', f'{x},{typ},1,{peer}', f'{x},-1,0,0,0',
                 f'{x},-1,1,0,1', 'NULL::bigint']:
        compare(db, f'SELECT * FROM pgadj_p0.graph_expand({args})')
    compare(db, f'SELECT edge_ref FROM pgadj_p0.graph_expand({x}) WHERE rel_type={typ}')
    print('PASS registration, scoped hook, constant seeds and filters')
    rescan(db, x, peer, typ)
    joins(db)
    grouped(db)
    statistics(db)
    all_edges(db)
    prepared(db)
    print("PASS generic plan with eight parameter sets")


def rescan(db, x, peer, typ):
    # Different direction, empty seed between nonempty ones, repeated seed,
    # typed peer and per-seed limits. Preserve duplicates and unmatched rows.
    values = f"""(VALUES (1,{x}::bigint,-1,1,0::bigint,1::bigint),
                        (2,NULL,-1,1,0,-1), (3,{peer},-1,-1,0,-1),
                        (4,{x},{typ},1,{peer},-1), (5,{x},-1,1,0,1),
                        (6,{x},-1,0,0,0)) AS s(i,seed,t,d,peer,lim)"""
    sql = f"""SELECT s.i,n.neighbor,n.edge_ref,n.rel_type,n.direction FROM {values}
              CROSS JOIN pgadj_p0.graph_expand(s.seed,s.t,s.d,s.peer,s.lim) n"""
    actual_plan, rows = compare(db, sql, operators=('Nested Loop', 'loops=6'))
    m = metrics(actual_plan)
    require(m['Seed scans'] == 5 and m['Null inputs'] == 1
            and m['Arcs before SQL filter'] == len(rows), actual_plan)
    require({int(r[0]) for r in rows} == {1, 3, 4, 5}, actual_plan)
    compare(db, sql.replace('CROSS JOIN', 'LEFT JOIN') + ' ON true')
    print('PASS six correlated scans including empty, NULL and repeated inputs')


# Ordinary relational operators own the seeks, joins and filters. Project
# physical TIDs to check *each* matching edge against the table, not just IDs.
FORK = """SELECT a.id,c.id,x.neighbor,pgadj_p0.edge_tid(x.edge_ref),pgadj_p0.edge_tid(y.edge_ref)
          FROM pgadj_p0.person a CROSS JOIN pgadj_p0.graph_expand(a.x1ref,-1,1) x
          JOIN (pgadj_p0.person c CROSS JOIN pgadj_p0.graph_expand(c.x1ref,-1,1) y)
            ON x.neighbor=y.neighbor
          WHERE a.id=8552 AND 'User'=ANY(a.labels) AND 'User'=ANY(c.labels)
            AND c.id IN (533,924,1148,1603,1978) AND x.edge_ref<>y.edge_ref"""
FORK_TABLE = """SELECT a.id,c.id,e.dst,e.ctid,f.ctid
                FROM pgadj_p0.person a JOIN pgadj_p0.edge e ON a.x1ref=e.src
                JOIN pgadj_p0.edge f ON e.dst=f.dst AND e.ctid<>f.ctid
                JOIN pgadj_p0.person c ON c.x1ref=f.src
                WHERE a.id=8552 AND 'User'=ANY(a.labels) AND 'User'=ANY(c.labels)
                  AND c.id IN (533,924,1148,1603,1978)"""
HOPS = """FROM pgadj_p0.person a CROSS JOIN pgadj_p0.graph_expand(a.x1ref,-1,1) x
          CROSS JOIN pgadj_p0.graph_expand(x.neighbor,-1,1) y
          JOIN pgadj_p0.person b ON b.kid=pgadj_p0.word(y.neighbor,2) AND b.x1ref=y.neighbor
          WHERE a.id=8552 AND 'User'=ANY(a.labels) AND x.edge_ref<>y.edge_ref
          AND 'User'=ANY(b.labels) AND b.age>=18"""
HOPS_TABLE = """FROM pgadj_p0.person a JOIN pgadj_p0.edge x ON x.src=a.x1ref
                JOIN pgadj_p0.edge y ON y.src=x.dst AND y.ctid<>x.ctid
                JOIN pgadj_p0.person b ON b.x1ref=y.dst
                WHERE a.id=8552 AND 'User'=ANY(a.labels) AND 'User'=ANY(b.labels) AND b.age>=18"""


def joins(db):
    _, rows = compare(db, FORK, operators=('Hash Join', 'Nested Loop'))
    require(rows and Counter(rows) == Counter(db.query(FORK_TABLE)), 'common-neighbor edge pairs')
    print(f'PASS two expansions joined by X1Ref, {len(rows)} edge pairs')
    _, rows = compare(db, 'SELECT b.id ' + HOPS, operators=('Nested Loop',))
    require(rows and Counter(rows) == Counter(db.query('SELECT b.id ' + HOPS_TABLE)), 'two-hop paths')
    print(f'PASS two-hop paths, {len(rows)} rows')
    kid = int(db.one('SELECT kid FROM pgadj_p0.person WHERE id=8552'))
    compare(db, f"""SELECT a.id,x.edge_ref FROM pgadj_p0.person a
                    CROSS JOIN pgadj_p0.graph_expand(a.x1ref,-1,1) x WHERE a.kid={kid}""",
            operators=('Index Scan using', 'Nested Loop'))
    print('PASS UBTree Index Scan feeding GraphExpand')


def grouped(db):
    # 1570 reaches some users through distinct edges. Deduplication is only
    # correct when the query requests it. Keep a total order for LIMIT/OFFSET.
    hops = HOPS.replace('8552', '1570')
    table = HOPS_TABLE.replace('8552', '1570')
    cases = [
        ('count(*),count(DISTINCT b.id)', '', ('Aggregate',)),
        ('b.age,count(*)', ' GROUP BY b.age ORDER BY count(*) DESC,b.age LIMIT 5 OFFSET 2',
         ('Aggregate', 'Sort', 'Limit')),
        ('DISTINCT b.id', ' ORDER BY b.id LIMIT 20', ('Limit', 'Sort')),
        ('b.id', ' ORDER BY b.id LIMIT 20', ('Limit', 'Sort')),
    ]
    for projection, suffix, ops in cases:
        prefix = 'SELECT ' + projection + ' '
        actual_plan, rows = compare(db, prefix + hops + suffix, ordered=True, operators=ops)
        expected = db.query(prefix + table + suffix)
        require(rows == expected, f'{projection} vs table: {rows} != {expected}')
        if not suffix:
            total, unique = map(int, rows[0])
            require(total > unique > 20, 'need duplicate paths')
            print(f'PASS count and count distinct, {total} paths to {unique} users')
        if projection.startswith('DISTINCT'):
            require('Aggregate' in actual_plan or 'Unique' in actual_plan, actual_plan)
            require(len(set(rows)) == len(rows) == 20, 'distinct top 20')
    _, empty = compare(db, 'SELECT count(*) ' + HOPS.replace('8552', '3270'))
    require(empty == [('0',)], 'empty aggregate did not produce zero')
    print('PASS grouped and distinct top-N, offset, duplicates and empty input')


def metrics(text):
    values = {}
    for line in text.splitlines():
        label, _, number = line.strip().partition(': ')
        if number.isdigit():
            values[label] = int(number)
    return values


def statistics(db):
    labels = ('Arcs before SQL filter', 'Arcs examined', 'XD frames', 'Dense directory blocks',
              'Dense groups', 'Dense shard heads', 'Dense internal blocks', 'Dense leaves',
              'Max tree height', 'Pruned children')
    for user in (3270, 8552, 4113):  # X1, XD, Dense on Pokec Small
        x = int(db.one(f'SELECT x1ref FROM pgadj_p0.person WHERE id={user}'))
        sql = f'SELECT * FROM pgadj_p0.graph_expand({x})'
        plain = '\n'.join(r[0] for r in db.query('EXPLAIN ' + sql))
        require('pgadj.GraphExpand ' in plain and 'Arcs examined' not in plain, plain)
        text, rows = compare(db, sql)
        profile = tuple(map(int, db.one(f'SELECT pgadj_p0.scan_profile({x})').strip('{}').split(',')))
        m = metrics(text)
        require(tuple(m[k] for k in labels) == profile and len(rows) == profile[0], text)
    require(m['Dense groups'] > 0 and len(rows) > 3, 'expected Dense seed')
    limited = metrics(plan(db, sql + ' LIMIT 3'))
    require(limited['Arcs before SQL filter'] == limited['Arcs examined'] == 3, limited)
    filtered = metrics(plan(db, sql + ' WHERE direction=42'))
    require(filtered['Arcs before SQL filter'] == len(rows), filtered)
    print('PASS X1/XD/Dense counters, SQL filtering and early LIMIT')


def all_edges(db):
    # A second oracle independent of the cursor. EXCEPT ALL detects even
    # balanced omissions and duplicates with unchanged total cardinality.
    for direction in (1, -1):
        fields = ('a.x1ref AS src,n.neighbor AS dst' if direction == 1
                  else 'n.neighbor AS src,a.x1ref AS dst')
        sql = f"""WITH g AS (
                    SELECT {fields},n.rel_type,pgadj_p0.edge_tid(n.edge_ref) AS pos
                    FROM pgadj_p0.person a
                    CROSS JOIN pgadj_p0.graph_expand(a.x1ref,-1,{direction}) n),
                  e AS (SELECT src,dst,rel_type,ctid AS pos FROM pgadj_p0.edge)
                  SELECT (SELECT count(*) FROM g),(SELECT count(*) FROM e),
                    (SELECT count(*) FROM (SELECT * FROM g EXCEPT ALL SELECT * FROM e) z),
                    (SELECT count(*) FROM (SELECT * FROM e EXCEPT ALL SELECT * FROM g) z)"""
        text = '\n'.join(r[0] for r in db.query('EXPLAIN ' + sql))
        require('pgadj.GraphExpand ' in text, text)
        expanded, base, extra, missing = map(int, db.query(sql)[0])
        require(expanded == base > 0 and extra == missing == 0,
                f'{direction}: {expanded=} {base=} {extra=} {missing=}')
        print(f'PASS {expanded} edge references in direction {direction}')


def ref(db, key):
    return int(db.one(f'SELECT x1ref FROM pgadj_p0.person WHERE kid={key} AND id={key}'))


def prepare(db):
    db.query('SET plan_cache_mode=force_generic_plan')
    db.query('''PREPARE pgadj_exp(bigint,integer,integer,bigint,bigint) AS
                SELECT * FROM pgadj_p0.graph_expand($1,$2,$3,$4,$5)''')


def prepared(db, rotation=0):
    a, b, dense = (ref(db, k) for k in (8552, 2, 4113))
    cases = [f'{a},-1,1,0,-1', 'NULL,-1,0,0,-1', f'{dense},-1,-1,0,2',
             f'{b},-1,0,0,0', f'{a},7,1,{b},-1', f'{dense},-1,0,0,-1',
             f'{b},-1,0,0,-1', f'{a},-1,1,0,-1']
    prepare(db)
    for args in cases[rotation:] + cases[:rotation]:
        sql = f'EXECUTE pgadj_exp({args})'
        text = plan(db, sql)
        require('pgadj.GraphExpand ' in text, text)
        expected = db.query(f'SELECT * FROM pgadj_p0.neighbors({args})')
        require(Counter(db.query(sql)) == Counter(expected), f'stale state: {args}')
    db.query('DEALLOCATE pgadj_exp')
    db.query('RESET plan_cache_mode')


if __name__ == '__main__':
    with DB() as connection:
        check(connection)
