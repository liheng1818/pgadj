"""Stream both stores, comparing every record with the planned state."""
import hashlib
import json
from pathlib import Path

import psycopg2

from fixture import connect_neo
from layout import READS, NEW, layout
from paired import CASES
from report import verified_pairs


def expected(pairs, graph):
    nodes, changes = {}, {}
    ne = graph.plan.edges
    for window, pair in pairs:
        op, slot = window['op'], window['slot']
        if op == 'demo' or op in READS:
            continue
        todo = {op:window['warm'] + window['count']}
        if op == 'mix':
            ops = pair['pgadj']['total_operations']
            todo = {'mix_create':ops.get('EC',0), 'mix_set':ops.get('EU',0)}
            if any(n != graph.mixed[slot][name] for name,n in todo.items()):
                raise ValueError('Unexpected mixed operation counts')
        for name, n in todo.items():
            for i in range(n):
                p = graph.parameters(name, slot, i)
                if name in ('ND','NC','NU'):
                    nodes[p['id']] = p.get('v')
                else:
                    s, t = p['s'], p['t']
                    if (s,t) in changes:
                        raise ValueError(f'Overlapping writes {s} {t}')
                    new = name in NEW or name == 'hot'
                    if new == (1 <= graph.rank(s,t) <= graph.degree(s)):
                        raise ValueError(f'Wrong edge pool {s} {t}')
                    ne += int(new) - int(name == 'ED')
                    changes[s,t] = p.get('v')
    return nodes, changes, ne


def mark(bits, i):
    byte, index = divmod(i,8)
    if bits[byte] & (1 << index):
        raise ValueError(f'Duplicate record at offset {i}')
    bits[byte] |= 1 << index


def check_nodes(rows, nodes, graph):
    limit = graph.plan.max_vid
    seen = bytearray((limit+7)//8)
    count = 0
    for kid, ts in rows:
        if not 1 <= kid <= limit or ts is None or nodes.get(kid,kid) != ts:
            raise ValueError(f'Wrong node {kid} {ts}')
        mark(seen,kid-1)
        count += 1
    if count != limit-graph.plan.requests('ND'):
        raise ValueError(f'Unexpected node count {count}')
    return count


def check_edges(rows, changes, ne, graph):
    pending = changes.copy()
    seen = bytearray((graph.plan.edges+7)//8)
    total = 0
    for s,t,ts in rows:
        if (s,t) in changes:
            if ts is None or pending.pop((s,t),None) != ts:
                raise ValueError(f'Wrong or duplicate mutation {s} -> {t} at {ts}')
        else:
            j = graph.rank(s,t)
            if not (1 <= s <= graph.a and 1 <= j <= graph.degree(s) and j == ts):
                raise ValueError(f'Wrong edge {s} -> {t} at {ts}')
            mark(seen,graph.prefix(s-1)+j-1)
        total += 1
    if total != ne or any(v is not None for v in pending.values()):
        raise ValueError(f'Missing edges or count mismatch {total} vs {ne}')


def verify():
    pairs,digest = verified_pairs()
    graph = layout()
    if graph.plan.names == ('demo',):
        Path("verified.json").write_text(json.dumps(dict(status='PASS', digest=digest, adjacency=[])))
        return
    for row,pair in pairs:
        code = row['op']
        if code in ("mix","demo"):
            continue
        query = CASES["EC" if code == "hot" else code]
        batch = [(query,graph.parameters(code,row["slot"],i)) for i in range(row["warm"]+row["count"])]
        if hashlib.sha256(json.dumps(batch,sort_keys=True).encode()).hexdigest() != pair["pgadj"]["input_sha256"]:
            raise ValueError(f"Incorrect parameters for {code}")
    nodes,changes,ne = expected(pairs,graph)
    with psycopg2.connect() as pg, pg.cursor() as cur:
        cur.execute("LOAD 'pgadj'; SET work_mem='96MB'")
        with pg.cursor('all_nodes') as stream:
            stream.execute("SELECT kid,ts FROM v")
            nv = check_nodes(stream,nodes,graph)
        with pg.cursor('all_edges') as stream:
            stream.execute("SELECT src,dst,ts FROM e")
            check_edges(stream,changes,ne,graph)
        print('PASS pgadj heap',nv,ne,flush=True)
        cur.execute("SET enable_mergejoin=off")
        for direct,owner,other in [('OUT','src','dst'),('IN','dst','src')]:
            cur.execute(f"""
              SELECT count(*), count(*) FILTER (WHERE a.eid IS NULL OR e.eid IS NULL OR
                   a.owner IS DISTINCT FROM e.{owner} OR a.neighbor IS DISTINCT FROM e.{other} OR
                   a.type_id IS DISTINCT FROM e.type_id OR a.visible_tid IS DISTINCT FROM e.ctid)
              FROM (SELECT i AS owner,x.eid,x.neighbor,x.type_id,x.visible_tid
                    FROM generate_series(1::bigint,%s::bigint) i
                    CROSS JOIN LATERAL pgadj.expand('lb',i,'{direct}') x) a
              FULL JOIN e ON e.eid=a.eid""",(graph.plan.max_vid,))
            size,bad = cur.fetchone()
            if (size,bad) != (ne,0):
                raise ValueError(f'{direct} adjacency mismatch {size} {bad}')
            print('PASS pgadj adjacency',direct,size,flush=True)
    with connect_neo() as d, d.session(database="neo4j",fetch_size=2000) as s:
        check_nodes(s.run("MATCH (n:V) RETURN n.kid,n.ts"),nodes,graph)
        check_edges(s.run("MATCH (a:V)-[r:R]->(b:V) RETURN a.kid,b.kid,r.ts"), changes,ne,graph)
        if s.run('MATCH ()-[r:R]->() RETURN count(r)').single()[0] != ne:
            raise ValueError('Unexpected relationship endpoints')
        print('PASS Neo4j graph',nv,ne,flush=True)
    Path("verified.json").write_text(json.dumps(dict(status='PASS',nodes=nv,edges=ne,
            adjacency=['OUT','IN'],digest=digest),indent=2)+'\n')


if __name__ == '__main__':
    verify()
