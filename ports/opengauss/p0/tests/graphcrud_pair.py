"""Compare EdgeRef and Neo4j on independent, initially empty test databases."""
import json
import os
from pathlib import Path
import sys
import tempfile

from graphcrud import build, verify_run
from fixture import connect_neo, chunks
from layout import layout
from p40 import Session, graph, profile, require
from paired import CASES
from plan import parse
from report import verified_pairs, report
from suite import measure
from verify import check_nodes, check_edges, expected


# This single-type fixture has exactly one possible promotion group per owner.
# Use the same inline/XD size classes and Dense constructors as managed writes.
BUILD = """
DO $build$
DECLARE
    r record;
    orig bigint[];
    img bigint[];
    root_id bigint;
BEGIN
    FOR r IN
        SELECT x, array_agg(CASE WHEN i=1 THEN pgadj_p0.pack_peer(peer,7)
                                 ELSE h END ORDER BY peer,h,i) AS pairs
        FROM (SELECT src AS x,dst AS peer,pgadj_p0.edge_ref(ctid) AS h
              FROM pgadj_p0.edge
              UNION ALL SELECT dst,src,-pgadj_p0.edge_ref(ctid)
              FROM pgadj_p0.edge) arcs CROSS JOIN generate_series(1,2) i
        GROUP BY x ORDER BY x
    LOOP
        orig := pgadj_p0.frame(r.x);
        img := orig;
        root_id := NULL;
        IF array_length(r.pairs,1)>188 THEN
            root_id := pgadj_p0.build_directory(r.x,pgadj_p0.type_entries(r.x,7,r.pairs));
        ELSE
            FOR j IN 1..(array_length(r.pairs,1)/2) LOOP
                img := pgadj_p0.edit_frame(img,r.x,r.pairs[j*2-1],r.pairs[j*2],false);
            END LOOP;
        END IF;
        PERFORM pgadj_p0.write_sparse(r.x,orig,img,root_id);
    END LOOP;
END;
$build$
"""


def prepare(g):
    with Session() as db, connect_neo() as driver, driver.session(database='neo4j') as neo:
        require(profile(db) == 'B', 'need install_edgeref.sql')
        require(neo.run('MATCH (n) RETURN count(n)').single()[0] == 0, 'need empty Neo4j')
        db.query('BEGIN')
        db.query('LOCK TABLE pgadj_p0.person,pgadj_p0.edge,pgadj_p0.x1,pgadj_p0.xd,'
                 'pgadj_p0.dense IN ACCESS EXCLUSIVE MODE')
        db.check_empty()
        db.nodes(g.plan.vertices)
        db.query('UPDATE pgadj_p0.person SET ts=kid')
        neo.run('CREATE CONSTRAINT FOR (n:V) REQUIRE n.kid IS UNIQUE').consume()
        neo.run('CALL db.awaitIndexes(60)').consume()
        for lo in range(1, g.plan.vertices+1, 10000):
            neo.run('UNWIND range($lo,$hi) AS i CREATE (:V {kid:i,ts:i})',
                    lo=lo, hi=min(lo+9999, g.plan.vertices)).consume()
        for rows in chunks(g.edges(), 1000):
            # Integers are generated locally by the upstream workload.
            batch = ','.join('(%d,%d,%d)' % tuple(r) for r in rows)
            db.query('INSERT INTO pgadj_p0.edge(src,dst,rel_type,ts) '
                     'SELECT a.x1ref,b.x1ref,7,e.v FROM (VALUES '+batch+') AS e(s,t,v) '
                     'JOIN pgadj_p0.person a ON a.kid=e.s JOIN pgadj_p0.person b ON b.kid=e.t')
            stats = neo.run('UNWIND $rows AS r MATCH (a:V {kid:r[0]}),(b:V {kid:r[1]}) '
                            'CREATE (a)-[:R {ts:r[2]}]->(b)', rows=rows).consume().counters
            require(stats.relationships_created == len(rows), 'short Neo4j batch')
        db.query(BUILD)
        people, arcs = graph(db)
        require((len(people), len(arcs)) == (g.plan.vertices, 2*g.plan.edges), 'short graph')
        db.query('COMMIT')
        for t in ['person', 'edge', 'x1', 'xd', 'dense']:
            db.query('ANALYZE pgadj_p0.' + t)
        return dict(opengauss=db.one('SELECT version()'), neo4j=driver.get_server_info().agent,
                    fsync=db.one('SHOW fsync'), sync=db.one('SHOW synchronous_commit'))


def main():
    names = [*CASES, 'hot', 'mix']
    plan = parse(['smoke', *names, *sys.argv[1:]])
    require(set(plan.names) == set(names), 'need all GraphCRUD operations')
    output = Path(tempfile.mkdtemp(prefix='paired-og-', dir=Path.cwd()))
    print('GraphCRUD results', output, flush=True)
    os.chdir(output)
    Path('raw').mkdir()
    Path('plan.json').write_text(plan.dump())
    Path('mode').write_text(plan.mode)
    Path('scenarios').write_text(' '.join(plan.names))
    g = layout()
    metadata = prepare(g)
    print('Loaded', plan.vertices, plan.edges, metadata, flush=True)
    for row in plan.windows():
        fingerprints = [measure(row,v,plan,engine='opengauss' if v=='pgadj' else None)
                        for v in row['order']]
        require(fingerprints[0] == fingerprints[1], 'different workload inputs')
    pairs, digest = verified_pairs()
    summary = verify_run(g, pairs)
    nodes, changes, ne = expected(pairs, g)
    with connect_neo() as driver, driver.session(database='neo4j') as s:
        check_nodes(s.run('MATCH (n:V) RETURN n.kid,n.ts'), nodes, g)
        check_edges(s.run('MATCH (a:V)-[r:R]->(b:V) RETURN a.kid,b.kid,r.ts'), changes, ne, g)
        require(s.run('MATCH ()-[r]->() RETURN count(r)').single()[0] == ne, 'extra edge')
        require(s.run('MATCH (n) RETURN count(n)').single()[0] == summary['vertices'], 'extra vertex')
    check = dict(status='PASS', digest=digest, nodes=summary['vertices'], edges=ne,
                 adjacency=['OUT','IN'], windows=2*len(pairs),
                 upstream=(build/'UPSTREAM').read_text().strip(), **metadata)
    Path('verified.json').write_text(json.dumps(check, indent=2)+'\n')
    report()


if __name__ == '__main__':
    main()
