"""Read-only checks outside the upstream benchmark. Require fresh Pokec copies."""
import csv
from collections import Counter
import json
from pathlib import Path
import subprocess

from pokec_check import bag

SQL = Path(__file__).with_suffix('.sql').read_text()
BIG = dict(p1=True, p2=42, p3="Here is some text that is not extremely short",
           p4="Short text", p5=234.434, p6=11.11, p7=False)
LABELS = [f'L{i}' for i in range(1, 8)]


def expected(cases, users):
    vertices, edges = [], []
    for case in cases:
        kind, p = case['kind'], case['params']
        if kind == 'update':
            vertices.append((['User'], dict(users[p['id']], property=-1)))
        elif kind in ('large', 'batch'):
            vertices.extend([(LABELS, BIG)] * (100 if kind == 'batch' else 1))
        elif kind == 'user_temp':
            vertices.append((['UserTemp'], {'id': p['id']}))
        elif kind in ('empty', 'pair'):
            vertices.append(([], {}))
            if kind == 'pair':
                vertices.append(([], {}))
                edges.append(('TempEdge', None, None))
        elif kind in ('edge', 'temp'):
            edges.append(('TempEdge' if kind == 'edge' else 'Temp', p['from'], p['to']))
    return vertices, edges


def check_pg(records, cases, users):
    vertices, edges = expected(cases, users)
    new = sum(labels != ['User'] for labels, _ in vertices)
    if records['vertex_count'] != 10000 + new or records['edge_count'] != 121716 + len(edges):
        raise ValueError('Unexpected graph size')
    actual = []
    keys, refs, anonymous = set(), set(), set()
    for record in records['vertex_state']:
        v = record.copy()
        k, ref, labels = v.pop('kid'), v.pop('x1ref'), v.pop('labels')
        if (v.pop('x1_key') != k or k in keys or ref in refs
                or (k < 0) != (labels != ['User']) or (k >= 0 and k != v['id'])):
            raise ValueError('Invalid vertex mapping')
        if not labels:
            anonymous.add(k)
        keys.add(k)
        refs.add(ref)
        actual.append((sorted(labels), {k: val for k, val in v.items() if val is not None}))
    if bag(actual) != bag(vertices):
        raise ValueError('Unexpected label or property changes')
    links = []
    for r in records['link_state']:
        s, d = r['src_key'], r['dst_key']
        if s == d or r['ts'] is not None or r['outgoing'] != 1 or r['incoming'] != 1:
            raise ValueError('Incorrect relationship or missing reciprocal arc')
        links.append((r['type_name'], None if s in anonymous else s, None if d in anonymous else d))
    if Counter(links) != Counter(edges):
        raise ValueError('Wrong endpoints or relationship types')


def neo_audit(cases, users):
    vertices, edges = expected(cases, users)
    counts = [("MATCH (a)", 10000 + sum(labels != ["User"] for labels, _ in vertices)),
              ("MATCH ()-[r]->()", 121716 + len(edges)),
              ("MATCH (a) WHERE NOT a:User OR a.property IS NOT NULL", len(vertices)),
              ("MATCH ()-[r]->() WHERE type(r)<>'Friend'", len(edges))]
    for encoded, n in bag(vertices).items():
        labels, props = json.loads(encoded)
        # Keys and labels here are fixed by the pinned fixture, never arguments
        # supplied by a caller. Preserve JSON types and escape string values.
        values = ','.join(k + ':' + json.dumps(v) for k, v in props.items())
        names = ''.join(':' + label for label in labels)
        counts.append((f'MATCH (a{names}) WHERE size(labels(a))={len(labels)} '
                       f'AND properties(a)={{{values}}}', n))
    for (typ, src, dst), n in Counter(edges).items():
        where = ('size(labels(a))=0 AND size(labels(b))=0' if src is None else
                 f'a:User AND b:User AND a.id={int(src)} AND b.id={int(dst)}')
        counts.append((f'MATCH (a)-[r:{typ}]->(b) WHERE a<>b AND size(keys(r))=0 AND {where}', n))
    text = ' UNION ALL '.join(f'{query} WITH count(*) AS n RETURN {i} AS metric, n'
                              for i, (query, _) in enumerate(counts))
    return text + ';', {i: n for i, (_, n) in enumerate(counts)}


def verify_state(args, cases, users):
    # Out of band. Neither command contributes a request or timing sample.
    result = subprocess.run(['gsql', '-X', '-A', '-t', '-q', '-v', 'ON_ERROR_STOP=1'],
                            input=SQL, text=True, capture_output=True, check=True)
    records = dict(vertex_state=[], link_state=[])
    counts = []
    for line in result.stdout.splitlines():
        if line.startswith('{'):
            row = json.loads(line)
            records['vertex_state' if 'x1_key' in row else 'link_state'].append(row)
        elif line.strip().isdigit():
            counts.append(int(line))
    records['vertex_count'], records['edge_count'] = counts
    check_pg(records, cases, users)
    query, expected_counts = neo_audit(cases, users)
    result = subprocess.run(['cypher-shell', '-a', f'bolt://{args.address}:{args.port}',
                             '-d', args.database, '--format', 'plain', '--non-interactive'],
                            text=True, input=query + '\n', capture_output=True, check=True)
    rows = csv.reader(result.stdout.splitlines(), skipinitialspace=True)
    if next(rows) != ['metric', 'n'] or {int(k): int(n) for k, n in rows} != expected_counts:
        raise ValueError('Unexpected Neo4j graph state')
