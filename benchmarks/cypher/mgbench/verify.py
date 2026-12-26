"""Rebuild expected graph state and compare both stores after all transactions."""
from collections import defaultdict
import hashlib
import json
from pathlib import Path

import psycopg2

from fixture import connect_neo
from graph_crud import parameters
from paired import CASES
from report import verified_pairs


def expected(pairs):
    nodes = {i:i for i in range(1,100001)}
    changes = defaultdict(dict)
    ne = 1000000
    for window,pair in pairs:
        op=window['op']
        if op in ('demo','NR','ER','RL','RC'):
            continue
        todo = {op:window['warm']+window['count']}
        if op=='mix':
            all_ops = pair['pgadj']['total_operations']
            todo = {'mix_create':all_ops.get('EC',0),'mix_set':all_ops.get('EU',0)}
        for name,n in todo.items():
            for i in range(n):
                p = parameters(name,window['slot'],i)
                if name=='ND':
                    del nodes[p['id']]
                elif name in ('NC','NU'):
                    if (name=='NU') != (p['id'] in nodes):
                        raise ValueError(f'unexpected key {p}')
                    nodes[p['id']] = p['v']
                else:
                    s,t=p['s'],p['t']
                    if t in changes[s]:
                        raise ValueError(f'overlapping writes {s} {t}')
                    is_new=name in ('EC','EM0','hot','mix_create')
                    original=(t-s)%40000
                    if is_new == (4<=original<=100 and original%4==0):
                        raise ValueError(f'wrong edge pool {s} {t}')
                    ne+=int(is_new)-int(name=='ED')
                    changes[s][t]=p.get('v')
    return nodes,changes,ne


def check_nodes(rows,nodes):
    expected_nodes=nodes.copy()
    for kid,ts in rows:
        if kid not in expected_nodes or expected_nodes.pop(kid) != ts:
            raise ValueError(f'wrong/duplicate node {kid} {ts}')
    if expected_nodes:
        raise ValueError(f'{len(expected_nodes)} missing nodes')


def check_edges(rows,changes,ne):
    sources=set(range(1,40001))
    total=0
    for s,edges in rows:
        sources.remove(s)
        targets={1+(s-1+4*j)%40000:j for j in range(1,26)}
        for t,ts in changes.get(s,{}).items():
            if ts is None:
                del targets[t]
            else:
                targets[t]=ts
        for t,ts in edges:
            if t not in targets or targets.pop(t) != ts:
                raise ValueError(f'wrong/duplicate edge {s} -> {t} at {ts}')
            total+=1
        if targets:
            raise ValueError(f'missing edges from {s}')
    if sources or total!=ne:
        raise ValueError(f'missing edge groups {len(sources)} or count mismatch {total} vs {ne}')


def verify():
    pairs,digest=verified_pairs()
    for row,pair in pairs:
        if row["op"] in ("mix","demo"):
            continue
        code = row["op"]
        query = CASES["EC" if code == "hot" else code]
        batch = [(query, parameters(code,row["slot"],i)) for i in range(row["warm"]+row["count"])]
        if hashlib.sha256(json.dumps(batch,sort_keys=True).encode()).hexdigest() != pair["pgadj"]["input_sha256"]:
            raise ValueError(f"Incorrect parameters for {code}")
    nodes,changes,ne=expected(pairs)
    with psycopg2.connect() as pg, pg.cursor() as cur:
        cur.execute("LOAD 'pgadj'; SET work_mem='96MB'; SET statement_timeout='120s'")
        cur.execute("SELECT kid,ts FROM v")
        check_nodes(cur,nodes)
        with pg.cursor('all_edges') as edge_stream:
            edge_stream.itersize=1000
            edge_stream.execute("SELECT src, array_agg(ARRAY[dst,ts]) FROM e GROUP BY src")
            check_edges(edge_stream,changes,ne)
        print('PASS pgadj heap',len(nodes),ne,flush=True)
        cur.execute("SET enable_mergejoin=off")
        for direct,owner,other in [('OUT','src','dst'),('IN','dst','src')]:
            cur.execute(f"""
              SELECT count(*), count(*) FILTER (WHERE a.eid IS NULL OR e.eid IS NULL OR
                   a.owner IS DISTINCT FROM e.{owner} OR a.neighbor IS DISTINCT FROM e.{other} OR
                   a.type_id IS DISTINCT FROM e.type_id OR a.visible_tid IS DISTINCT FROM e.ctid)
              FROM (SELECT i AS owner,x.eid,x.neighbor,x.type_id,x.visible_tid
                    FROM generate_series(1,40000) i
                    CROSS JOIN LATERAL pgadj.expand('lb',i::bigint,'{direct}') x) a
              FULL JOIN e ON e.eid=a.eid""")
            size,bad=cur.fetchone()
            if (size,bad)!=(ne,0):
                raise ValueError(f'{direct} adjacency mismatch {size} {bad}')
            print('PASS pgadj adjacency',direct,size,flush=True)
    with connect_neo() as d, d.session(database="neo4j",fetch_size=500) as s:
        check_nodes(s.run("MATCH (n:V) RETURN n.kid,n.ts"),nodes)
        check_edges(s.run("MATCH (a:V)-[r:R]->(b:V) RETURN a.kid,collect([b.kid,r.ts])"), changes,ne)
        if s.run('MATCH ()-[r:R]->() RETURN count(r)').single()[0]!=ne:
            raise ValueError('unexpected relationship endpoints')
        print('PASS Neo4j graph',len(nodes),ne,flush=True)
    Path("verified.json").write_text(json.dumps(dict(status='PASS',nodes=len(nodes),edges=ne,
            adjacency=['OUT','IN'],digest=digest),indent=2)+'\n')


if __name__ == '__main__':
    verify()
