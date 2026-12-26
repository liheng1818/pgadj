"""End-to-end tests on an empty mutable graph. No storage calls for mutations."""
from concurrent.futures import ThreadPoolExecutor
import json
import threading

from lifecycle import DB, graph, require


def cypher(db, q, width=1, **params):
    columns = ','.join(f'c{i} bigint' for i in range(width))
    return db.query(f"SELECT * FROM pgadj.cypher('lb',$q${q}$q$,$p${json.dumps(params)}$p$) "
                    f"AS t({columns})")


def run(db):
    require(not graph(db)[0], 'use a fresh database')
    for i in range(1, 5):
        require(cypher(db, 'create (x:V {ts:$v, kid:$k}) return x.kid', k=i, v=-i)
                == [(str(i),)], 'create')
    require(cypher(db, 'MATCH (x:V) WHERE x.kid = 1 RETURN x.ts') == [('-1',)], 'filter')
    edge = ('MATCH (x:V {kid:$s}) MATCH (y:V {kid:$t}) '
            'MERGE (x)-[link:R]->(y) SET link.ts=$now RETURN link.ts')
    gate = threading.Barrier(8, timeout=20)

    def writer(i):
        with DB() as other:
            gate.wait()
            require(cypher(other, edge, s=1, t=2, now=i) == [(str(i),)], 'MERGE')

    with ThreadPoolExecutor(max_workers=8) as pool:
        list(pool.map(writer, range(8)))
    require(len(graph(db)[1]) == 2, 'MERGE created duplicate edges')
    create = ('MATCH (a:V {kid:$s}),(b:V {kid:$t}) '
              'CREATE (a)-[e:R {ts:$v}]->(b) RETURN e.ts')
    db.query('BEGIN')
    cypher(db, create, s=2, t=3, v=17)
    db.query('ROLLBACK')
    require(len(graph(db)[1]) == 2, 'rollback')
    with DB() as reader:
        reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        degree = 'MATCH (v:V {kid:1})-[e:R]->(p:V) RETURN count(e)'
        require(cypher(reader, degree) == [('1',)], 'before growth')
        for i in range(1, 304):
            cypher(db, create, s=1, t=(i % 4)+1, v=11)
        require(cypher(reader, degree) == [('1',)], 'snapshot across promotion')
        reader.query('COMMIT')
    require(cypher(db, degree) == [('304',)], 'degree including loops')
    require(cypher(db, degree.replace('RETURN','WHERE e.ts >= 11 RETURN'))
            == [('303',)], 'filtered count')
    require(cypher(db, 'MATCH (a:V {kid:1})-[e:R]->(p:V) RETURN p.kid AS k, e.ts AS v '
                       'ORDER BY v DESC, k ASC LIMIT $n', 2, n=3)
            == [('1', '11')]*3, 'ordered limit with ties')
    require(cypher(db, 'MATCH (a:V {kid:1})<-[e:R]-(p:V) RETURN count(e)')
            == [('75',)], 'reverse loops')
    require(cypher(db, 'MATCH (v:V {kid:9})-[r:R]->(p:V) RETURN count(r)') == [('0',)], 'empty count')
    require(cypher(db, 'MATCH (v:V {kid:9}) RETURN v.ts') == [], 'empty seek')
    for bad in ('MATCH (x:Wrong {kid:1}) RETURN x.kid', 'MATCH (x:V {kid:1}) RETURN y.ts',
                'CREATE (x:V {kid:$missing}) RETURN x.ts', 'CREATE (x:V {kid:$bad}) RETURN x.kid',
                'CREATE (x:V {kid:1}) RETURN x.kid', 'MATCH (x:V {kid:1}) DELETE x',
                'MATCH (x:V {kid:1}) RETURN x.ts; MATCH (x) RETURN x', 'MATCH ('):
        try:
            cypher(db, bad, bad='17')
        except RuntimeError:
            continue
        raise AssertionError(f'accepted invalid input {bad}')
    require(cypher(db, degree) == [('304',)], 'changes after rejected operations')
    graph(db)
    cypher(db, 'MATCH (x:V {kid:1}) DETACH DELETE x')
    require(not graph(db)[1], 'detach cleanup')
    print('Cypher PASS: 8-way MERGE, snapshot, rollback, filtered count, order, rejects, detach')


if __name__ == '__main__':
    with DB() as session:
        run(session)
