"""Native Cypher columns, labels, type routing and UBTree in an empty EdgeRef DB."""
from concurrent.futures import ThreadPoolExecutor
import json
import threading
import time

from p40 import Session, graph, profile, report, require
from p40_movers import VALUE


def cy(db, query, columns='k bigint', **params):
    # Dollar quoting is used only for the literals in this test.
    return db.query("SELECT * FROM pgadj.cypher('lb',$cy$"+query+"$cy$,$arg$"+
                    json.dumps(params)+"$arg$::jsonb) AS t("+columns+")")


def reject(db, query, columns='k bigint'):
    try:
        cy(db, query, columns)
    except RuntimeError:
        return
    raise AssertionError('accepted '+query)


def schema(db):
    require(profile(db)=='EdgeRef', 'requires EdgeRef')
    db.check_empty()
    for column in ['age integer', 'active boolean', 'born date', 'meta jsonb', 'scores int[]', '"Nick" varchar(64)']:
        db.query('ALTER TABLE pgadj_p0.person ADD COLUMN '+column)
    for column in ['weight numeric(10,2)', 'commentary text', 'valid boolean']:
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN '+column)
    db.query('CREATE INDEX p4_age ON pgadj_p0.person USING ubtree(age)')
    db.query('CREATE UNIQUE INDEX p4_nick ON pgadj_p0.person USING ubtree("Nick")')
    db.query('CREATE INDEX p4_weight ON pgadj_p0.edge USING ubtree(weight)')
    require(db.one("SELECT count(*) FROM pg_class c JOIN pg_am am ON am.oid=c.relam "
                   "WHERE c.relname IN ('p4_age','p4_weight','p4_nick') AND am.amname='ubtree'")=='3',
            'expected UBTrees')


def nodes(db):
    name = "李 / 'SET n:Fake' $7"
    require(cy(db, """CREATE (n:Person:Team:Member {kid:1,name:$v,age:21,active:true,
               born:'2001-01-01',meta:$info,Nick:'one'}) RETURN n.name,n.age,n.active,n.born,n.Nick""",
               'n text,a int,f boolean,b date,nick varchar', v=name, info={'code': 42}) ==
            [(name,'21','t','2001-01-01','one')], 'typed round trip')
    require(json.loads(cy(db,'MATCH (n:Member {kid:1}) RETURN n.meta','m jsonb')[0][0]) ==
            {'code':42}, 'json')
    require(cy(db,"MATCH (n:Person {Nick:'one'}) SET n.scores=$list RETURN n.scores",
               't int[]',list=[4,7,9])==[('{4,7,9}',)],'array property')
    require(cy(db,"CREATE (n:Person {kid:2,name:'Bo',age:$a,active:false,Nick:'two'}) RETURN n.kid",
               a=32)==[('2',)], 'node')
    require(not cy(db,'MATCH (n:Person {kid:1}) SET n:Temp;'),'unexpected rows')
    require(cy(db,'MATCH (n:Temp) RETURN n.kid')==[('1',)],'label-only SET')
    cy(db,'MATCH (n:Temp {kid:1}) REMOVE n:Temp')
    require(not cy(db,'MATCH (n:Temp) RETURN n.kid'),'label-only REMOVE')
    require(cy(db,'MATCH (n:Team:Member:Person) WHERE n.age>=20 AND n.active=true RETURN n.kid')
            == [('1',)],'label intersection')
    require(not cy(db,'MATCH (n:Team:Member:Unknown) RETURN n.kid'),'wrong third label')
    require(cy(db,'MATCH (n:Person) RETURN n.kid,n.age AS age ORDER BY age DESC LIMIT 1',
               'id bigint,a int')==[('2','32')], 'sort')
    require(cy(db,'MATCH (n:Person {kid:1}) SET n:Admin:Team RETURN labels(n)','l text[]')
            == [('{V,Admin,Member,Person,Team}',)], 'set union')
    require(cy(db,'MATCH (n:Admin {kid:1}) REMOVE n:Admin:Team RETURN n.kid')==[('1',)],'remove labels')
    require(not cy(db,'MATCH (n:Admin) RETURN n.kid'), 'stale labels')
    require(cy(db,'MATCH (n:Person {kid:1}) SET n.age=$new,n.active=false RETURN n.age,n.active',
               'a int,b bool',new=24)==[('24','f')],'multi SET')
    cy(db,'MATCH (n:Person {kid:1}) REMOVE n.active')
    require(cy(db,'MATCH (n:Person) WHERE n.active IS NULL RETURN n.kid')==[('1',)],'NULL filter')
    reject(db, "CREATE (n:Person {kid:3,Nick:'two'}) RETURN n.kid")
    for prop in ('x1ref','ctid','labels','missing'):
        reject(db, 'MATCH (n:Person) RETURN n.'+prop)
    reject(db, 'MATCH (n:Person) RETURN n.age')
    reject(db, "MATCH (n:Person {kid:1}) SET n.age='wrong' RETURN n.age", 'a int')
    reject(db, 'MATCH (n:Person {kid:1}) SET n.kid=22 RETURN n.kid')
    reject(db, 'MATCH (n:Person {kid:1}) SET n.age=1,n.age=2 RETURN n.kid')
    require(len(graph(db)[0])==2,'failed statement left a vertex')
    require(db.one('SELECT count(*) FROM pgadj_p0.x1') == '2', 'failed statement left an orphan X1')


PAIR = 'MATCH (a:Person {kid:1}),(b:Person {kid:2}) '
KNOWS = 'MATCH (a:Person {kid:1})-[r:KNOWS]->(b:Person {kid:2}) '


def edges(db):
    require(cy(db,PAIR+'CREATE (a)-[r:KNOWS {valid:true,weight:$w}]->(b) RETURN r.weight',
               'w numeric',w=3.5)==[('3.50',)],'edge create')
    cy(db,PAIR+"CREATE (a)-[r:LIKES {weight:5.25}]->(b) RETURN a.kid")
    for _ in range(2):
        require(cy(db,PAIR+"MERGE (a)-[r:LIKES {weight:5.25}]->(b) SET r.valid=true RETURN r.weight",
                   'w numeric')==[('5.25',)],'merge key')
    require(cy(db,'MATCH (a:Person {kid:2})<-[r:LIKES|KNOWS]-(b:Member) '
               'RETURN b.kid,type(r),r.weight AS w ORDER BY w','k bigint,t text,w numeric')
            == [('1','KNOWS','3.50'),('1','LIKES','5.25')],'reverse disjunction')
    require(cy(db,'MATCH ()-[r:KNOWS]->() RETURN count(r)')==[('1',)],'type scan')
    require(cy(db,'MATCH (a:Member {kid:1})-[r:KNOWS|LIKES]->(b) RETURN type(r),b.kid '
               'ORDER BY b.kid','t text,k bigint') in
            [[('KNOWS','2'),('LIKES','2')],[('LIKES','2'),('KNOWS','2')]],'covered relation')
    require(cy(db,'MATCH (a:Member)-[r]->(b) RETURN count(r)')==[('2',)],'all types')
    require(not cy(db,'MATCH (a:Person {kid:1})-[r:UNKNOWN]->(b) RETURN b.kid'),'unknown type')
    require(cy(db,PAIR+'MERGE (a)-[r:KNOWS]->(b) SET r.weight=4 RETURN r.weight','w numeric')
            == [('4.00',)],'typed merge')
    cy(db,KNOWS+'SET r.commentary=$v', v=VALUE)
    with Session() as r:
        r.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        before = graph(r)
        address = 'SELECT ctid FROM pgadj_p0.edge WHERE commentary IS NOT NULL'
        old = r.one(address)
        db.query('BEGIN')
        require(cy(db,KNOWS+'SET r.weight=7.75,r.valid=false RETURN r.weight,r.valid',
                   'w numeric,v boolean')==[('7.75','f')],'move')
        require(db.one(address)!=old,'no real EdgeRef relocation')
        graph(db)
        db.query('ROLLBACK')
        require(db.one(address)==old and graph(db)==before,'rollback')
        cy(db,KNOWS+'SET r.weight=9.75')
        require(db.one(address)!=old and cy(db,KNOWS+'RETURN r.commentary','s text')==
                [(VALUE,)],'relocated payload')
        require(r.one(address)==old and graph(r)==before and cy(r,
            'MATCH (a)-[r:KNOWS {weight:4}]->(b) RETURN a.kid')==[('1',)],'old snapshot')
        r.query('COMMIT')
    require(not cy(db,'MATCH (a)-[r:KNOWS {weight:4}]->(b) RETURN a.kid'),'old index entry visible')
    require(cy(db,KNOWS+'WHERE r.weight>9 RETURN r.valid','v boolean')==[('t',)],'edge filter')
    require(cy(db,'MATCH (a {kid:1})-[r:LIKES]->(b {kid:2}) WITH r,r.weight AS w DELETE r RETURN w',
               'w numeric')==[('5.25',)],'typed delete')
    graph(db)


def index_scans():
    # Check the actual index counters after separate Cypher-only sessions exit.
    def scans():
        with Session() as s:
            return {k:int(n) for k,n in s.query("SELECT indexrelname,idx_scan FROM pg_stat_user_indexes "
                     "WHERE indexrelname IN ('p4_age','p4_weight')")}
    before=scans()
    with Session() as s:
        s.query('SET enable_seqscan=off')
        for i in range(3):
            require(cy(s,'MATCH (a:Member {age:$v}) RETURN a.kid',v=24)==[('1',)],'node seek')
            require(cy(s,'MATCH (a)-[r:KNOWS]->(b) WHERE r.weight>=9 RETURN a.kid')==
                    [('1',)],'edge seek')
    for _ in range(20):
        after=scans()
        if len(after)==2 and all(after[k]>=before.get(k,0)+3 for k in after):
            report(index_scans={k:after[k]-before.get(k,0) for k in after})
            return
        time.sleep(.15)
    raise AssertionError((before,after))


def concurrent(db):
    gate=threading.Barrier(4,timeout=15)
    def create(i):
        with Session() as s:
            cy(s,'CREATE (n:Person {kid:$k,age:12})', k=i)
            gate.wait()
            cy(s,'MATCH (a:Person {kid:1}),(b:Person {kid:$k}) CREATE (a)-[r:SAME]->(b) '
               'SET r.weight=$w', k=i,w=i)
            for j in range(5):
                cy(s,KNOWS+'SET r.weight=$w RETURN r.commentary','txt text',w=10*i+j)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(create,range(3,7)))
    require(cy(db,'MATCH (a {kid:1})-[r:SAME]->(b) RETURN count(r)')==[('4',)],'type race')
    require(cy(db,KNOWS+'RETURN r.weight','w numeric')[0][0] in
            {'34.00','44.00','54.00','64.00'},'lost update')
    graph(db)
    cy(db,'MATCH (a:Member {kid:1}) DETACH DELETE a')
    people,arcs=graph(db)
    require(len(people)==5 and not arcs,'detach cleanup')


def dense_types(db):
    # A second graph component, with both a promoted and a small type.
    cy(db,'CREATE (a:Hub {kid:100})')
    for i in range(101,205):
        cy(db,'CREATE (b:Peer {kid:$i})', i=i)
        cy(db,'MATCH (a:Hub {kid:100}),(b:Peer {kid:$i}) '
           'CREATE (a)-[r:KNOWS {weight:$i}]->(b)', i=i)
    require(db.one('SELECT count(*) FROM pgadj_p0.x1 WHERE dense_root<>0')=='1','no Dense owner')
    pair='MATCH (a:Hub {kid:100}),(b:Peer {kid:101}) '
    cy(db,pair+'CREATE (a)-[r:LIKES {weight:-1.25}]->(b)')
    cy(db,pair+'CREATE (a)-[r:KNOWS {weight:5}]->(b)')
    count='MATCH (a:Hub {kid:100})-[r:KNOWS|LIKES]->(b:Peer) RETURN count(r)'
    require(cy(db,count)==[('106',)], 'Dense type union')
    require(cy(db,'MATCH (a:Hub {kid:100})-[r:KNOWS]->(b:Peer) '
               'RETURN b.kid,r.weight AS score ORDER BY score DESC LIMIT 2','id bigint,v numeric')
            ==[('204','204.00'),('203','203.00')], 'typed top k')
    query='MATCH (a:Hub {kid:100})-[r:KNOWS]->(b:Peer {kid:101}) '
    require(cy(db,query+'WHERE r.weight=5 SET r.commentary=$v RETURN r.weight',
               'v numeric',v=VALUE)==[('5.00',)],'parallel predicate')
    require(cy(db,query+'SET r.valid=true RETURN r.valid','v boolean')==[('t',),('t',)],
            'parallel mutation')
    require(cy(db,'MATCH (b:Peer {kid:101})<-[r:LIKES]-(a:Hub) RETURN r.weight','v numeric')
            ==[('-1.25',)],'wrong type modified')
    graph(db)
    cy(db,'MATCH (a:Hub {kid:100}) DETACH DELETE a')
    require(not graph(db)[1],'mixed Dense detach')
    report(mixed_dense=True, parallel=True, types=2, arcs=106)


if __name__ == '__main__':
    with Session() as db:
        schema(db)
        nodes(db)
        edges(db)
        index_scans()
        concurrent(db)
        dense_types(db)
        report(result='PASS',typed_properties=True,labels=True,types=True,relocated=True,
               old_snapshot=True,rollback=True,concurrent=True)
