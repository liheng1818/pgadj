"""GraphMatch regressions on a fresh Pokec Small database. No data changes."""
import json
import re

from graph_plan import enable, plan
from test_db import DB, require


def match(pattern, columns='id bigint', params="'{}'::jsonb"):
    return f"SELECT * FROM pgadj.cypher('lb',$q${pattern}$q$, {params}) AS r({columns})"


def graph_plan(db, sql, *operators):
    text = plan(db, sql)
    require(text.count('pgadj.GraphMatch ') == 1, text)
    require(not re.search('Join|Nested Loop|GraphExpand|Function Scan', text), text)
    for op in operators:
        require(op in text, text)
    return text


def check(db):
    enable(db)
    start = 'MATCH (s:User {id:1570})'
    graph_plan(db, match(start + ' RETURN s.id'), 'UBTree starts: 1', 'Ustore scans: 0')
    graph_plan(db, match('MATCH (n:User) RETURN count(*)'), 'Ustore scans: 1')
    interval = match('MATCH (n:User) WHERE n.id>=9995 AND n.id<9998 RETURN n.id')
    graph_plan(db, interval, 'UBTree starts: 1')
    require(sorted(db.query(interval)) == [('9995',),('9996',),('9997',)], 'UBTree range and residual')
    require(db.one(match('MATCH (n:User {id:$id}) RETURN count(*)',params="'{\"id\":null}'::jsonb")) == '0', 'NULL key')

    metadata = match(start + '-[r:Friend]->() RETURN labels(s),type(r) LIMIT 1',
                     'labels text[],type_name text')
    require(db.query(metadata) == [('{V,User}','Friend')], 'label and relationship metadata')
    hops = match(start + '-->()-->(n) RETURN count(*)')
    graph_plan(db, hops, 'Step 2: Fixed', 'Topology matches: 332', 'Property batches: 0',
               'Vertex rows fetched: 0', 'Edge rows fetched: 0')
    require(db.one(hops) == '332', 'fixed paths')
    require(db.one(match(start + '-->(a), (s)-->(b) RETURN count(*)')) == '156', 'shared trail')
    require(db.one(match(start + '--(a)--(s) RETURN count(*)')) == '14', 'undirected edge reuse')
    cycle = match(start + '-[*1..2]->(s) RETURN count(*)')
    graph_plan(db, cycle, 'DFS Expand(Into)')
    require(db.one(cycle) == '7', 'positive-length return to start')
    exact = match(start + '-[*2]->(n) RETURN count(*),count(DISTINCT n.id)', 'a bigint,b bigint')
    require(db.query(exact) == [('332', '207')], 'exact-length multiplicity')
    require(db.one(match(start + '-[:Missing*0..2]->(n) RETURN DISTINCT n.id')) == '1570',
            'zero hops, missing type')
    require(db.one(match(start + '-[:Friend*1..2]->(m)-[:Friend]->(s) RETURN count(*)')) == '57',
            'mixed steps')
    bfs = match(start + '-[*1..3]->(n:User) RETURN DISTINCT n.id')
    graph_plan(db, bfs, 'BFS pruning', 'BFS arcs: 4374', 'Rows emitted: 2148')
    dfs = match(start + '-[*1..3]->(n:User) RETURN n.id')
    graph_plan(db, dfs, 'DFS Expand(All)', 'Rows emitted: 7310')
    results = db.query(bfs)
    require(len(results) == len(set(results)) and set(results) == set(db.query(dfs))
            and ('1570',) in results, 'BFS endpoint set')
    graph_plan(db, match(start + '-[*2..3]->(n) RETURN DISTINCT n.id'), 'DFS Expand(All)')
    require(('5659',) in db.query(match(start + '-[*1..2]->(n) WHERE n.age>=18 RETURN DISTINCT n.id')),
            'endpoint predicate pruned an intermediate node')
    early = match(start + '-[*1..]->(n) RETURN n.id LIMIT 1')
    graph_plan(db, early, 'Topology matches: 1', 'Limit stops: 1')
    query = match(start + '-->(n) RETURN n.age ORDER BY n.id DESC SKIP 1 LIMIT 3')
    require(db.query(query) == [('25',), ('19',), ('18',)], 'hidden order key')
    trace = match('MATCH p=(a)<-[rs:Friend*1..1]-(b:User {id:1570})-->(c) '
                  'RETURN p,rs,length(p) LIMIT 1', 'p jsonb,rs jsonb,d bigint')
    path, rels, length = db.query(trace)[0]
    a, first, b, second, c = json.loads(path)['elements']
    require(length == '2' and json.loads(rels) == [first] and b['key'] == 1570
            and first['start'] == second['start'] == 1570
            and (first['end'], second['end']) == (a['key'], c['key']), 'path order')
    upper(db)
    parameters(db)
    print('PASS GraphMatch topology, trail, endpoint pruning, path order, native upper operators and rescan')


def upper(db):
    db.query("SET work_mem='1MB'")
    try:
        grouped = match("MATCH (n:User) RETURN n.gender AS g,count(*),count(DISTINCT n.age),"
                        "count(n.property) ORDER BY g", "g text,c bigint,d bigint,n bigint")
        require(db.query(grouped) == db.query("SELECT gender,count(*),count(distinct age),"
                "count(property) FROM pgadj_p0.person GROUP BY 1 ORDER BY 1"), "grouped results")
        counts = match("MATCH (n:User) RETURN count(DISTINCT n.gender),count(DISTINCT n.id)",
                       "a bigint,b bigint")
        require(db.query(counts) == [('2','10000')], 'distinct text and bigint')
        require(db.query(match("MATCH (n:User {id:-99999}) RETURN count(n.id),count(*)",
                               "a bigint,b bigint")) == [('0','0')], 'empty global group')
        query = match("MATCH (n:User) RETURN n ORDER BY n.id", "v jsonb")
        text = graph_plan(db,query,"Group and order disk KB")
        require(re.search(r"Group and order disk KB: [1-9]",text), text)
        for _ in range(2):
            require(len(db.query(query+' LIMIT 3')) == 3,'parent LIMIT and temp cleanup')
    finally:
        db.query('RESET work_mem')


def parameters(db):
    query = 'MATCH (s:User {id:$id})-[*1..2]->(n:User) RETURN DISTINCT n.id'
    db.query('SET plan_cache_mode=force_generic_plan')
    db.query('PREPARE gm(jsonb) AS SELECT count(*) FROM ' + match(query, params='$1').split(' FROM ', 1)[1])
    for seed, size in [(1570, 209), (3270, 0), (1570, 209), (None, 0)]:
        arg = 'NULL' if seed is None else "'" + json.dumps({'id': seed}) + "'"
        sql = f'EXECUTE gm({arg})'
        graph_plan(db, sql, 'BFS pruning')
        require(int(db.one(sql)) == size, 'generic parameters leaked between executions')
    db.query('DEALLOCATE gm')
    db.query('RESET plan_cache_mode')
    # Outer SQL supplies correlated parameters only. All graph hops still
    # execute inside one GraphMatch node.
    sql = """SELECT x.seq,count(*) FROM (VALUES
             (1,'{"id":3270}'::jsonb),(2,'{"id":1570}'::jsonb),
             (3,'{"id":3270}'::jsonb),(4,'{"id":1570}'::jsonb)) x(seq,j)
             CROSS JOIN """ + match(query, params='x.j').split(' FROM ', 1)[1] + ' GROUP BY x.seq ORDER BY 1'
    require('Scans: 4' in plan(db, sql), 'expected four rescans')
    require(db.query(sql) == [('2', '209'), ('4', '209')], 'correlated parameters leaked')


if __name__ == '__main__':
    with DB() as connection:
        check(connection)
