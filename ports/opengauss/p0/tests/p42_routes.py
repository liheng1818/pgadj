"""Force real splits and exercise the route of a relocated Ustore row."""
from p40 import Session, graph, profile, report, require
from p40_correctness import grow
from cypher import cypher


def seed(db, compact):
    db.nodes(1)
    owner = db.one('SELECT x1ref FROM pgadj_p0.person WHERE kid=1')
    # With 64 buckets of 60 entries, 4096 live loops require a local tree.
    # Many distinct types force a directory of compact entries instead.
    for i in range(1, (95 if compact else 4096) + 1):
        typ = 'R' if not compact or i == 1 else f'T{i}'
        if i % 100 == 1:
            db.query('BEGIN')
        cypher(db, 'MATCH (a:V {kid:1}),(b:V {kid:1}) '
                   f'CREATE (a)-[r:{typ} {{ts:$v}}]->(b)', v=i)
        if i % 100 == 0:
            db.query('COMMIT')
    db.query('COMMIT')
    graph(db)
    return owner


def check(db, compact):
    x = seed(db, compact)
    locations = f"""SELECT e.ts,pgadj_p0.dense_route({x},7,n.edge_ref),
                    pgadj_p0.bucket(n.edge_ref),n.edge_ref
                    FROM pgadj_p0.neighbors({x},7,1,{x}) n JOIN pgadj_p0.edge e
                    ON pgadj_p0.edge_tid(n.edge_ref)=e.ctid"""
    if compact:
        ts = 1
        require(db.one(f'SELECT route FROM ({locations}) t(ts,route,b,h)') == '-1',
                'missing compact representation')
    else:
        # Pick an actual tree shard. Do not assume a particular TID hash.
        ts = int(db.one(f"""SELECT max(t.ts) FROM ({locations}) t(ts,route,b,h)
                             JOIN pgadj_p0.dense d ON pgadj_p0.ref(3,d.ctid)=t.route
                             WHERE d.shard=-5"""))
        require(db.one('SELECT count(*) FROM pgadj_p0.dense WHERE shard=-7') != '0',
                'missing internal pages')
    lookup = locations + f' WHERE e.ts={ts}'
    for salt in (501, 502):
        before, = db.query(lookup)
        db.query('BEGIN')
        db.query('DECLARE old_route NO SCROLL CURSOR FOR ' + lookup)
        old, new = grow(db, 1, 1, ts, salt)
        after, = db.query(lookup)
        require(old != new and before[3] != after[3], 'no physical relocation')
        require(before[:3] == after[:3], 'changed shard or bucket')
        require(db.query('FETCH NEXT FROM old_route') == [before], 'changed old snapshot')
        db.query('COMMIT')
        graph(db)
    cypher(db, 'MATCH (v:V {kid:1}) DETACH DELETE v')
    require(graph(db) == ({}, {}), 'detach left data')
    report(test='compact' if compact else 'tree', stable_route=True, snapshot=True, detach=True)


if __name__ == '__main__':
    with Session() as db:
        db.check_empty()
        profile(db)
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        check(db, False)
        check(db, True)
        db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
        report(result='PASS')
