"""Dense EdgeRef v2 routes, tree fences and compact directory entries."""
from p40 import Session, graph, profile, report, require
from p40_correctness import grow
from cypher import cypher


def seed(db, compact):
    # Model 95 already relocated self loops, all retaining one bucket. Use
    # real Ustore TIDs, never forged addresses. Only the fixture owner writes.
    db.nodes(1)
    owner = db.one('SELECT x1ref FROM pgadj_p0.person WHERE kid=1')
    typ = 'i+6' if compact else '7'
    db.query(f"""DO $fixture$
    DECLARE
        x bigint := {owner};
        first_ref bigint;
        h bigint;
    BEGIN
        PERFORM pgadj_p0.lock_ref(x,false);
        FOR i IN 1..95 LOOP
            INSERT INTO pgadj_p0.edge(src,dst,rel_type,ts) VALUES(x,x,{typ},i)
                RETURNING pgadj_p0.edge_ref(ctid,coalesce(first_ref,pgadj_p0.edge_ref(ctid))) INTO h;
            first_ref := h;
            PERFORM pgadj_p0.edit_side(x,x,h,{typ},false,true);
        END LOOP;
    END;
    $fixture$""")
    graph(db)
    return owner


def check(db, compact):
    x = seed(db, compact)
    def location():
        return db.query(f"SELECT dense_root,pgadj_p0.dense_route({x},7,n.edge_ref),"
                        "pgadj_p0.bucket(n.edge_ref),n.edge_ref FROM pgadj_p0.x1,"
                        f"pgadj_p0.neighbors({x},7,1,{x}) n WHERE kid=1")
    rows = location()
    route = rows[0][:3]
    if compact:
        require(route[1]=='-1', 'missing compact representation')
    else:
        require(db.one('SELECT count(*) FROM pgadj_p0.dense WHERE shard=-6')=='2', 'need two leaves')
    with Session() as old:
        old.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        snapshot = graph(old)
        # Move across leaves, then change a high key and move it again.
        for ts in ([1,1] if compact else [1,95,1]):
            db.query('BEGIN')
            before, after = grow(db,1,1,ts,ts+500)
            db.query('COMMIT')
            require(before!=after, 'no physical relocation')
            require(all(r[:3]==route for r in location()), 'changed directory, shard or bucket')
            graph(db)
        require(graph(old)==snapshot, 'changed old snapshot')
        old.query('COMMIT')
    if not compact:
        db.expect('EU',1,1,[222]*95,222)
        db.expect('ER',1,1,[222]*95)
        graph(db)
    cypher(db, 'MATCH (v:V {kid:1}) DETACH DELETE v')
    require(graph(db)==({},{}), 'detach left data')
    report(test='compact' if compact else 'tree', stable_route=True, snapshot=True, detach=True)


if __name__=='__main__':
    with Session() as db:
        db.check_empty()
        require(profile(db)=='EdgeRef', 'EdgeRef database required')
        db.query('ALTER TABLE pgadj_p0.edge ADD COLUMN payload text')
        check(db, False)
        check(db, True)
        db.query('ALTER TABLE pgadj_p0.edge DROP COLUMN payload')
        report(result='PASS')
