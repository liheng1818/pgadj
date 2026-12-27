"""Native Dense lifecycle on a disposable, empty EdgeRef installation."""
from collections import Counter
import json
from cypher import cypher
from test_db import DB, require
from lifecycle import graph
from graph_match import enable, graph_plan, match

CREATE = ('MATCH (x:V {kid:1}),(y:V {kid:$t}) '
          'CREATE (x)-[e:R]->(y) SET e.ts=$t RETURN e.ts')
MATCH = 'MATCH (a:V {kid:1})-[e:R]->(b:V {kid:$t}) '
COUNT = 'MATCH (a:V {kid:1})-[e:R]->() RETURN count(e)'


def verify(db, expected):
    edges = Counter(db.query("SELECT src,dst,rel_type,ctid FROM pgadj_p0.edge"))
    require(sum(edges.values()) == expected, 'wrong edge count')
    wrong = db.one('''SELECT count(*) FROM pgadj_p0.edge
                      WHERE pgadj_p0.edge_type_at(pgadj_p0.edge_ref(ctid),src,dst) IS DISTINCT FROM rel_type
                         OR pgadj_p0.edge_type_at(pgadj_p0.edge_ref(ctid),src,0) IS NOT NULL''')
    require(wrong == '0', 'incorrect edge type or endpoint validation')
    for d, fields in [(1,'p.x1ref,n.neighbor'),(-1,'n.neighbor,p.x1ref')]:
        found = db.query(f"""SELECT {fields},n.rel_type,pgadj_p0.edge_tid(n.edge_ref)
                    FROM pgadj_p0.person p CROSS JOIN pgadj_p0.neighbors(p.x1ref,7,{d}) n""")
        require(Counter(found) == edges, f'wrong endpoints, type or EdgeRef in direction {d}')
    require(cypher(db,COUNT) == [(str(expected),)], 'wrong Cypher count')


def vertices(db):
    db.query("ALTER TABLE pgadj_p0.person ADD COLUMN score numeric(6,2) DEFAULT 12.50")
    db.query("CREATE UNIQUE INDEX native13_name ON pgadj_p0.person USING ubtree(name)")
    db.query("BEGIN")
    try:
        cmd = """SELECT * FROM pgadj.cypher('lb',$q$CREATE (n:V:Team {kid:4,name:'test'})
                 RETURN n,labels(n),n.score$q$) AS t(obj jsonb,l text[],s numeric)"""
        [(obj, labels, score)] = db.query(cmd)
        require(labels == '{V,Team}' and score == '12.50', 'default value or labels')
        require(json.loads(obj)['properties'] == {'name':'test','score':12.5}, 'projected row')
        require(cypher(db, 'CREATE (n:V {kid:5,ts:$ts}) RETURN n.ts', ts=37) == [('37',)],
                'typed parameter')
        cypher(db, 'UNWIND range(1,100) AS i CREATE (:V)')
        require(db.one("SELECT count(DISTINCT kid) FROM pgadj_p0.person") == '102', 'batch keys')
        require(db.one("SELECT count(*) FROM pgadj_p0.x1") == '102', 'missing X1')
    finally:
        db.query("ROLLBACK")
    for name in ['person','x1']:
        require(db.one(f"SELECT count(*) FROM pgadj_p0.{name}") == '0', 'rollback left '+name)
    # Autocommit consecutive writes. This batch is longer than the key
    # allocator's retry budget. The next transaction must not retrace it.
    cypher(db, 'UNWIND range(1,100) AS i CREATE (:V)')
    cypher(db, 'CREATE (:V)')
    require(db.one("SELECT count(DISTINCT kid) FROM pgadj_p0.person") == '101', 'cross-xact keys')
    for key, in db.query("SELECT kid FROM pgadj_p0.person"):
        cypher(db, 'MATCH (v:V {kid:$key}) DELETE v', key=int(key))
    require(db.one("SELECT count(*) FROM pgadj_p0.x1") == '0', 'orphan X1 after deletes')
    db.query("DROP INDEX pgadj_p0.native13_name")
    db.query("ALTER TABLE pgadj_p0.person DROP COLUMN score")


def check(db):
    for name in ['person','edge','x1','xd','dense']:
        require(db.one(f'SELECT count(*) FROM pgadj_p0.{name}')=='0', 'requires an empty EdgeRef graph')
    require(db.one("SELECT count(*) FROM pg_proc p JOIN pg_language l ON l.oid=p.prolang "
                   "JOIN pg_namespace n ON n.oid=p.pronamespace WHERE n.nspname IN ('pgadj','pgadj_p0') "
                   "AND l.lanname<>'c'") == '0', 'non-native routine')
    require(db.one("SELECT count(*) FROM pg_class c JOIN pg_namespace n ON n.oid=c.relnamespace "
                   "WHERE n.nspname IN ('pgadj','pgadj_p0') AND c.relkind='S'") == '0', 'sequence')
    vertices(db)
    db.query('BEGIN')
    try:
        cypher(db, 'CREATE ()-[:TempEdge]->()')
        people, arcs = graph(db)
        require(len(people)==2 and sum(arcs.values())==2, 'new endpoints in one command')
    finally:
        db.query('ROLLBACK')
    require(graph(db)==({}, {}), 'rollback left new endpoints')
    require(db.one("SELECT count(*) FROM pgadj_p0.relationship_types WHERE type_name='TempEdge'")=='0',
            'rolled-back type still in catalog')
    db.query("SELECT count(pgadj_p0.create_person(i,'V')) FROM generate_series(1,135)i")
    for k in range(1,135):
        require(cypher(db,CREATE,t=k)==[(str(k),)], 'edge create')
    verify(db,134)
    db.query("CREATE INDEX native13_ts ON pgadj_p0.edge USING ubtree(ts)")
    enable(db)
    for pattern in ['(a)-[e:R]->(b)', '(b)<-[e:R]-(a)']:
        query=match(f"MATCH {pattern} WHERE e.ts>=120 RETURN a.kid,b.kid ORDER BY b.kid",
                    "a bigint,b bigint")
        graph_plan(db,query,"Edge UBTree starts: 1")
        require(db.query(query)==[('1',str(k)) for k in range(120,135)],'edge anchor or direction')
    x=db.one("SELECT x1ref FROM pgadj_p0.person WHERE kid=1")
    require(db.one(f"SELECT pgadj_p0.degree_counts({x},7)")=='{133,0,1}', 'wrong loop count')
    require(int(db.one("SELECT count(*) FROM pgadj_p0.dense"))>0, 'not dense')
    before=db.query("SELECT ctid,shard,writes,peer,edge_ref FROM pgadj_p0.dense ORDER BY ctid")
    db.query('BEGIN')
    try:
        db.query("DECLARE prior NO SCROLL CURSOR FOR SELECT pgadj_p0.degree_counts("+x+",7)")
        require(cypher(db,CREATE,t=135)==[('135',)], 'uncommitted edge')
        require(db.one("FETCH NEXT FROM prior")=='{133,0,1}', 'old statement snapshot')
        verify(db,135)
    finally:
        db.query("ROLLBACK")
    verify(db,134)
    require(db.query("SELECT ctid,shard,writes,peer,edge_ref FROM pgadj_p0.dense ORDER BY ctid")==before,
            'changed Dense metadata after rollback')
    delete=MATCH+'WITH e,e.ts AS old DELETE e RETURN old'
    for k in range(134,24,-1):
        require(cypher(db,delete,t=k)==[(str(k),)], 'delete')
    verify(db,24)
    db.query("SELECT pgadj_p0.maintain_dense(1)")
    require(db.one("SELECT count(*) FROM pgadj_p0.dense")=='0','Dense not reclaimed')
    verify(db,24)
    graph(db)
    cypher(db, 'MATCH (v:V {kid:1}) DETACH DELETE v')
    people, arcs = graph(db)
    require(len(people)==134 and 1 not in people and not arcs, 'orphan after detach')
    print('PASS Dense promotion, old snapshot, rollback, delete, demotion and both directions')


if __name__=='__main__':
    with DB() as db:
        check(db)
