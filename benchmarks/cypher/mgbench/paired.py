"""Driver adapters for the upstream mgbench fixed-query Python client."""
import csv
import hashlib
import json
import os
import time
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

import psycopg2
import psycopg2.extras
from neo4j import GraphDatabase
from neo4j.exceptions import Neo4jError

from layout import layout
from python_client import (Neo4jClient, PostgreSQLClient, calculate_latency_statistics,
                           execute_workload)

with Path(__file__).with_name("cases.tsv").open() as f:
    CASES = dict(csv.reader(f, delimiter="\t"))
DEMO = "MATCH (n:NodeA{id: $id}) RETURN n;"
NAMES = {q: code for code, q in CASES.items()}
NAMES[DEMO] = "demo"


def operation(query, params):
    # Both MERGE cases execute the same Cypher. Distinguish them by their edge pools.
    if query == CASES['EM0']:
        s,t = params['s'],params['t']
        return 'EM1' if 1 <= layout().rank(s,t) <= layout().degree(s) else "EM0"
    return NAMES[query]


def check(query, p, rows):
    op = NAMES[query]
    if op == "demo":
        ok = rows == [(p['id'],)]
    elif op == "RL":
        g, s = layout(), p['s']
        d = g.degree(s)
        ok = rows == [(g.target(s,j), j) for j in range(d,max(0,d-20),-1)]
    elif op == "RC":
        ok = rows == [(layout().degree(p['s']),)]
    elif op in ("NR","NC","ND"):
        ok = rows == [(p["id"],)]
    elif op in ("ER","ED"):
        ok = rows == [(layout().rank(p['s'],p['t']),)]
    else:
        ok = rows == [(p["v"],)]
    if not ok:
        raise ValueError(f"Result mismatch {op} {p} {rows[:25]}")


class Checked:
    def execute(self, query, params, max_attempts):
        start = time.perf_counter()
        for attempt in range(max_attempts):
            try:
                rows = self.fetch(query, params)
                check(query, params, rows)
                return (time.perf_counter()-start)*1000, attempt
            except (psycopg2.Error, Neo4jError) as e:
                code = getattr(e, 'pgcode', None) or getattr(e, 'code', None)
                if code not in ("40001", "40P01", "Neo.TransientError.Transaction.DeadlockDetected") or attempt+1 == max_attempts:
                    raise
                time.sleep(.001*(attempt+1))


class PgAdjClient(Checked, PostgreSQLClient):
    def __init__(self, host, port):
        super().__init__(host, port, os.environ["PGUSER"], "", os.environ["PGDATABASE"])
        self._cursor.close()
        self._cursor = self._conn.cursor()
        self._cursor.execute("LOAD 'pgadj'")
        self._cursor.execute("SET statement_timeout='30s'")
        psycopg2.extras.register_composite('pgadj.vertex', self._conn)
        self._prepared = {}

    def fetch(self, query, params):
        if query not in self._prepared:
            op = NAMES[query]
            graph = 'demo' if op == 'demo' else 'lb'
            cols = {'demo':'n pgadj.vertex', 'RL':'dst bigint, ts bigint'}.get(op,'v bigint')
            name = f'mg{len(self._prepared)}'
            self._cursor.execute(f'PREPARE {name}(jsonb) AS SELECT * FROM pgadj.cypher(%s,%s,$1) AS t({cols})',
                                 (graph,query))
            self._prepared[query] = f"EXECUTE {name}(%s)"
        self._cursor.execute(self._prepared[query], (json.dumps(params),))
        rows = self._cursor.fetchall()
        if query == DEMO:
            return [(v.properties['id'],) for v, in rows]
        return rows


class NeoClient(Checked, Neo4jClient):
    def __init__(self, host, port):
        self._driver = GraphDatabase.driver(f'bolt://{host}:{port}', auth=None, connection_timeout=10)
        self._session = self._driver.session(database='neo4j')

    def fetch(self, query, params):
        result = self._session.run(query, parameters=params)
        rows = [tuple(r) for r in result]
        result.consume()
        if query == DEMO:
            return [(v['id'],) for v, in rows]
        return rows


def paired_execute(context, queries, workers):
    cfg = context.vendor_args
    g = layout()
    if cfg["plan"] != g.plan.fingerprint():
        raise ValueError("mgbench run plan does not match the prepared graph")
    warm = int(cfg["warm"])
    batch = queries[warm:]
    if len(batch) < workers or warm < workers or len(queries) != int(cfg["count"]):
        raise ValueError('Invalid query or warmup count')
    args = SimpleNamespace(num_workers=workers, validation=False, time_dependent_execution=0,
                           paired=True, vendor="paired-"+context.vendor_name, host=context.client_bolt_address,
                           port=int(cfg["port"]), warmup=queries[:warm], max_retries=4)
    if context.vendor_name == "pgadj" and cfg.get("engine") == "opengauss":
        args.vendor = "paired-opengauss"
    results, spans = execute_workload(batch,args)
    done = [len(x['durations']) for x in results]
    if not all(done) or sum(done) != len(batch):
        raise RuntimeError(f'Incomplete run {done}')
    stats = calculate_latency_statistics(results)
    elapsed = max(spans)
    count = len(batch)
    reads = Counter(p.get("s",p.get("id")) for q,p in batch
                    if NAMES[q] in ("ER","NR","RC","RL"))
    return dict(read_samples=sum(reads.values()), unique_sources=len(reads),
                busiest_source_count=max(reads.values(),default=0), count=count, queries_executed=count, duration=elapsed, throughput=count/elapsed,
                retries=sum(x['attempts'] for x in results), num_workers=workers, latency_stats=stats,
                metadata={}, completed_per_worker=done, warmup=warm,
                total_operations=dict(Counter(operation(q,p) for q,p in queries)),
                operations=dict(Counter(operation(q,p) for q,p in batch)),
                input_sha256=hashlib.sha256(json.dumps(queries,sort_keys=True).encode()).hexdigest())


class SharedResults:
    """One writer per slot. No socket server or result transfer on the timed path."""
    def __init__(self, workers, limit):
        from multiprocessing import RawArray
        self.samples = [RawArray("d", limit) for _ in range(workers)]
        self.size = RawArray("i", workers)
        self.attempts = RawArray("i", workers)

    def __setitem__(self, worker, aggregate):
        n = len(aggregate['durations'])
        self.samples[worker][:n] = aggregate['durations']
        self.size[worker] = n
        self.attempts[worker] = aggregate['attempts']

    def collect(self):
        return [dict(worker=i, durations=d[:self.size[i]], attempts=self.attempts[i])
                for i,d in enumerate(self.samples)]
