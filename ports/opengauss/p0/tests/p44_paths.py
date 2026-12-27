"""In-place update, MERGE, TID recheck and delete-returning regression."""
from p40 import Session, graph, profile, report, require
from p40_correctness import grow
from p40 import assert_locks
from p40_movers import VALUE

PLAIN = 'MATCH (a:V {kid:1}),(b:V {kid:2}) MERGE (a)-[r:R]->(b) RETURN r.ts'
REVERSE = 'MATCH (b:V {kid:2})<-[r:R]-(a:V {kid:1}) SET r.ts=$v RETURN r.ts'


def run(db):
    db.check_empty()
    require(profile(db)=='EdgeRef', 'EdgeRef required')
    db.nodes(3)
    require(db.fetch_params(PLAIN,{})==[(None,)], 'plain MERGE insert')
    db.expect('ED',1,2,[None])
    db.expect('EC',1,2,[11],11)
    db.expect('EC',1,2,[12],12)
    db.expect('EC',2,1,[31],31)
    db.query('BEGIN')
    before=graph(db)
    require(db.fetch_params(REVERSE,dict(v=45))==[(45,),(45,)], 'reverse SET')
    require(db.one("SELECT count(*) FROM pg_locks WHERE pid=pg_backend_pid() AND "
                   "locktype='advisory' AND objsubid=2 AND (classid::bigint >> 24) IN (1,3)")=='0',
            'in-place update locked an owner or shard')
    require(graph(db)==before,'in-place update rewrote adjacency')
    db.query('ROLLBACK')
    db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
    db.query('BEGIN')
    grow(db,1,2,11,40)
    db.query('COMMIT')
    require(sorted(db.fetch_params(PLAIN,{}))==[(11,),(12,)], 'plain MERGE after move')
    for value in (51,52,53):
        db.expect('EU',1,2,[value,value],value)
        db.expect('ER',1,2,[value,value])
        graph(db)
    db.expect('ED',1,2,[53,53])
    db.expect('ED',1,2,[])
    db.expect('ER',2,1,[31])
    db.verify([(2,1,31)])
    db.clear_fixture()
    db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
    report(result='PASS', in_place_structure_locks=0, merge=True, reverse=True, parallel=True)


def dense_pair(db):
    # Both owners promote, split and then shrink. Each update moves 100
    # parallel edges whose handles route to multiple physical shards.
    db.nodes(200)
    db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
    db.query(f"ALTER TABLE pgadj_p0.edge ALTER COLUMN payload SET DEFAULT '{VALUE}'")
    for v in range(100):
        db.expect('EC',1,2,[v],v)
    for k in range(3,181):
        db.expect('EC',1,k,[k],k)
        db.expect('EC',k,2,[k],k)
    people,_ = graph(db)
    x,y = people[1],people[2]
    pid=int(db.one('SELECT pg_backend_pid()'))
    def routes():
        result=db.query(f'SELECT pgadj_p0.dense_route({x},7,n.edge_ref),'
                        f'pgadj_p0.dense_route({y},7,n.edge_ref),pgadj_p0.bucket(n.edge_ref),n.edge_ref '
                        f'FROM pgadj_p0.neighbors({x},7,1,{y}) n')
        return sorted(tuple(map(int,row)) for row in result)
    before=routes()
    wanted={(pid,h) for row in before for h in row[:2]}
    require(len(wanted)>8 and len(before)==100, 'missing shard splits')
    with Session() as reader:
        reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        snap=graph(reader)
        db.query('BEGIN')
        db.expect('EU',1,2,[700]*100,700)
        after=routes()
        require([r[:3] for r in before]==[r[:3] for r in after], 'moved between shards')
        require(not ({r[3] for r in before} & {r[3] for r in after}), 'incomplete moves')
        assert_locks(db,[pid],[x,y],wanted)
        db.query('COMMIT')
        graph(db)
        db.expect('ED',1,2,[700]*100)
        for k in range(3,161):
            db.expect('ED',1,k,[k])
            db.expect('ED',k,2,[k])
        for key in (1,2):
            require(int(db.one(f'SELECT pgadj_p0.maintain_dense({key})'))>0,'no demotion')
        require(db.one('SELECT count(*) FROM pgadj_p0.dense')=='0', 'orphaned Dense storage')
        require(graph(reader)==snap,'old Dense snapshot changed')
        reader.query('COMMIT')
    db.verify([(1,k,k) for k in range(161,181)] + [(k,2,k) for k in range(161,181)])
    db.clear_fixture()
    db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
    report(result='PASS', dual_dense_moves=100, shards=len(wanted), demoted=2)


if __name__=='__main__':
    with Session() as db:
        run(db)
        dense_pair(db)
