"""Single-engine correctness run. Use a new build and an empty P3 database."""
import json
import os
from pathlib import Path
import sys
import tempfile

from lifecycle import graph, require
from og_client import OpenGaussClient

build = Path(os.environ['MGBENCH']).resolve(strict=True)
sys.path.insert(0, str(build))
from suite import measure
from paired import CASES
from layout import layout
from plan import parse, entry, path_for
from verify import expected, check_nodes, check_edges


def prepare(g):
    with OpenGaussClient() as db:
        require(not graph(db)[0], 'GraphCRUD requires an empty P3 graph')
        for key in range(1, g.plan.vertices+1):
            require(db.fetch(CASES['NC'], dict(id=key, v=key)) == [(key,)], 'seed node')
        for s, t, v in g.edges():
            require(db.fetch(CASES['EC'], dict(s=s, t=t, v=v)) == [(v,)], 'seed edge')
        print(f'Cypher seed PASS vertices={g.plan.vertices} edges={g.plan.edges}', flush=True)


def verify_run(g, windows):
    nodes, changes, edge_count = expected(windows, g)
    with OpenGaussClient() as db:
        people, arcs = graph(db)
        by_ref = {ref: k for k, ref in people.items()}
        count = check_nodes(((int(k), int(ts)) for k, ts in db.query(
            'SELECT kid,ts FROM pgadj_p0.person')), nodes, g)
        rows = db.query('SELECT src,dst,ts,rel_type FROM pgadj_p0.edge')
        require(all(int(t) == 7 for _, _, _, t in rows), 'invalid relationship type')
        check_edges(((by_ref[int(s)], by_ref[int(t)], int(v)) for s, t, v, _ in rows),
                    changes, edge_count, g)
        require(len(arcs) == 2*edge_count, 'adjacency cardinality')
        require(db.one('SELECT count(*) FROM pgadj_p0.person WHERE kid<>pgadj_p0.word(x1ref,2)') == '0',
                'X1 key mismatch')
    return dict(vertices=count, edges=edge_count, adjacency=len(arcs))


def main():
    names = [*CASES, 'hot', 'mix']
    plan = parse(['smoke', *names, *sys.argv[1:]])
    require(set(plan.names) == set(names), 'run all GraphCRUD cases')
    output = Path(tempfile.mkdtemp(prefix='og-graphcrud-', dir=Path.cwd()))
    os.chdir(output)
    print(f'GraphCRUD results {output}', flush=True)
    Path('raw').mkdir()
    Path('plan.json').write_text(plan.dump())
    g = layout()
    prepare(g)
    windows = []
    for w in plan.windows():
        measure(w, 'pgadj', plan, engine='opengauss')
        result = entry(json.loads(path_for(w, 'pgadj').read_text()), w)
        windows.append((w, {'pgadj': result}))
    summary = dict(engine='openGauss', workload='graphcrud', windows=len(windows),
                   timed=sum(w['count'] for w, _ in windows),
                   warmup=sum(w['warm'] for w, _ in windows),
                   retries=sum(r['pgadj']['retries'] for _, r in windows),
                   distribution=plan.distribution, threads=plan.threads,
                   upstream=(build/'UPSTREAM').read_text().strip(),
                   **verify_run(g, windows), result='PASS')
    Path('summary.json').write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary), flush=True)


if __name__ == '__main__':
    main()
