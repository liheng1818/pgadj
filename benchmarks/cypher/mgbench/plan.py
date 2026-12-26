"""Parse a complete, reproducible run plan before either database is started."""
import argparse
from dataclasses import asdict, dataclass
from decimal import Decimal, InvalidOperation
import hashlib
import json
import math
import os
from pathlib import Path

SCENARIOS = "demo NR ER RC RL NU EU EM1 NC EC EM0 ED ND hot mix".split()
CRUD = ("NC","NR","NU","ND","EC","ER","EU","ED")
VENDORS = ("pgadj", "neo4j")
SCALES = dict(tiny=10_000, small=100_000, medium=1_000_000, large=10_000_000, xlarge=100_000_000)
DISTRIBUTIONS = ("uniform", "powerlaw", "zipfian", "supernode")
C32_MAX = 2**32 - 1


def selection(names):
    unknown = set(names) - set(SCENARIOS)
    if unknown:
        raise ValueError(f"unknown scenarios {sorted(unknown)}, choose from {SCENARIOS}")
    return [op for op in SCENARIOS if op in names] if names else SCENARIOS.copy()


@dataclass(frozen=True)
class Plan:
    mode: str
    names: tuple
    threads: tuple
    vertices: int
    edges: int
    distribution: str
    seed: int
    variant: str
    connections: int
    warmup: int | None = None
    count: int | None = None

    @property
    def active(self):
        # A simple directed graph has at most a*(a-1) distinct non-loop edges.
        minimum = (3 + math.isqrt(4*self.edges)) // 2
        return max(4, minimum, min(self.edges, self.vertices * 2 // 5))

    @property
    def slots(self):
        return len(self.threads) * (1 if self.mode == "smoke" else 2)

    @property
    def write_budget(self):
        # A hot target cannot also be the isolated node scheduled for deletion.
        groups = sum(op in self.names for op in ("hot", "ND"))
        cap = (self.vertices-self.active)//(self.slots*groups) if groups else self.vertices
        if "NU" in self.names:
            cap = min(cap, self.active//2)
        return cap

    def windows(self):
        for rep in range(self.slots//len(self.threads)):
            for i, op in enumerate(SCENARIOS):
                if op not in self.names:
                    continue
                for w, workers in enumerate(self.threads):
                    if self.mode == "smoke":
                        warm, count = 12, 64
                    elif op in ("demo", "NR", "ER", "RC", "RL"):
                        warm, count = 500, 3200
                    elif op == "mix":
                        warm, count = 400, 2000
                    else:
                        warm, count = 120, 500
                    warm, count = max(workers, warm), max(2*workers, count)
                    if op not in ("demo", "NR", "ER", "RC", "RL", "mix"):
                        if self.write_budget < 2*workers:
                            raise ValueError("Too few independent write keys. Increase --vertices or reduce --threads.")
                        warm = min(warm, max(workers, self.write_budget//5))
                        count = min(count, self.write_budget-warm)
                    if self.count is not None:
                        warm, count = self.warmup, self.count
                        if op not in ("demo","NR","ER","RC","RL","mix") and warm+count>self.write_budget:
                            raise ValueError("Explicit window exceeds the write key budget. Split the run or enlarge the graph.")
                    order = VENDORS if (i+w+rep)%2 == 0 else VENDORS[::-1]
                    yield dict(op=op, rep=rep, workers=workers, slot=rep*len(self.threads)+w,
                               warm=warm, count=count, order=order, variant=self.variant)

    def requests(self, op):
        return sum(r["warm"] + r["count"] for r in self.windows() if r["op"] == op)

    @property
    def max_vid(self):
        return self.vertices + self.requests("NC")

    @property
    def eid_budget(self):
        # Use an upper bound for the mixed batch so even all CREATEs would fit.
        return self.edges + sum(self.requests(op) for op in ("EC", "EM0", "hot", "mix"))

    def dump(self):
        # Keep existing plan fingerprints valid when using the default windows.
        return json.dumps({k:v for k,v in asdict(self).items() if v is not None}, sort_keys=True)

    def fingerprint(self):
        return hashlib.sha256(self.dump().encode()).hexdigest()

    @classmethod
    def load(cls):
        data = json.loads(Path("plan.json").read_text())
        for key in ("names", "threads"):
            data[key] = tuple(data[key])
        return cls(**data)


def parse(argv):
    parser = argparse.ArgumentParser(description="Paired mgbench workloads for pgadj and Neo4j")
    parser.add_argument("mode", choices=("smoke", "compare", "crud"), help="crud selects the eight basic vertex and edge operations")
    parser.add_argument("scenarios", nargs="*", help="default: all 15 scenarios for smoke/compare, eight for crud")
    size = parser.add_mutually_exclusive_group()
    size.add_argument("--size", choices=SCALES)
    size.add_argument("--scale", help="positive multiple of 100000 vertices, e.g. 0.1")
    size.add_argument("--vertices", type=int)
    parser.add_argument("--edges", type=int, help="default: 10 per vertex on average")
    parser.add_argument("--threads", help="comma-separated client counts, e.g. 1,4,16")
    parser.add_argument("--warmup", type=int, help="untimed requests per window, use with --count")
    parser.add_argument("--count", type=int, help="measured requests per window, use with --warmup")
    parser.add_argument("--seed", type=int, default=2026)
    parser.add_argument("--distribution", choices=DISTRIBUTIONS, type=str.lower, default="uniform")
    a = parser.parse_intermixed_args(argv)
    try:
        if a.mode == "crud":
            if set(a.scenarios)-set(CRUD):
                raise ValueError("crud accepts only " + ", ".join(CRUD))
            a.mode = "compare"
            a.scenarios = a.scenarios or CRUD
        if a.scale is not None:
            scale = Decimal(a.scale)
            if not scale.is_finite() or not 0 < scale <= C32_MAX:
                raise ValueError("invalid scale")
            exact = scale * 100000
            if exact != int(exact):
                raise ValueError("--scale must give an integral vertex count")
            n = int(exact)
        else:
            n = a.vertices if a.vertices is not None else SCALES[a.size or "small"]
        edges = a.edges if a.edges is not None else n*10
        default = "4" if a.mode == "smoke" else "1,4"
        threads = tuple(int(x) for x in (default if a.threads is None else a.threads).split(","))
        connections = int(os.environ.get("PG_MAX_CONNECTIONS", "100"))
        if not 4 <= n <= C32_MAX or not 4 <= edges <= min(C32_MAX,n*(n-1)):
            raise ValueError("need >=4 vertices and edges, no more than V*(V-1) edges and C32 IDs")
        if not 4 <= connections <= 262143:
            raise ValueError("PG_MAX_CONNECTIONS must be 4..262143 for PostgreSQL 18 with 3 reserved slots")
        if min(threads) < 1 or len(threads) != len(set(threads)):
            raise ValueError("--threads needs distinct positive integers")
        if max(threads) > connections-3:
            raise ValueError("Raise PG_MAX_CONNECTIONS to at least max(--threads)+3")
        if (a.warmup is None) != (a.count is None):
            raise ValueError("Specify both --warmup and --count")
        if a.count is not None and min(a.warmup,a.count)<max(threads):
            raise ValueError("Warmup and measured batch must cover every client")
        variant = next((k for k,v in SCALES.items() if n==v and edges==10*v), "custom")
        plan = Plan(a.mode, tuple(selection(a.scenarios)), threads, n, edges,
                    a.distribution, a.seed, variant, connections, a.warmup, a.count)
        if plan.max_vid > min(C32_MAX,65536+4*n):
            raise ValueError("C32 VID budget exhausted including creates")
        if plan.eid_budget > C32_MAX:
            raise ValueError("C32 EID budget exhausted including potential creates")
        return plan
    except (ValueError, InvalidOperation) as exc:
        parser.error(str(exc))


def windows(mode, names=()):
    """Read old reports without plan.json using their original slot numbering."""
    plan = parse([mode, *names])
    for row in plan.windows():
        if mode == "smoke":
            row['slot'] = 1
            row['order'] = row['order'][::-1]
        row["variant"] = "default"
        yield row


def path_for(row, vendor):
    return Path('raw') / f"{row['rep']+1}-{row['op']}-{row['workers']}-{vendor}.json"


def entry(doc, row=None):
    node = doc
    path = []
    for _ in range(5):
        keys = [k for k in node if k != '__run_configuration__']
        if len(keys) != 1:
            raise ValueError(f"Unexpected result keys {keys}")
        path.append(keys[0])
        node = node[keys[0]]
    if row:
        op = row['op']
        expected = ['graphcrud', row['variant'], 'crud', op]
        if op == 'demo':
            expected = ['demo', 'default', 'test', 'get_node_by_id']
        elif op == 'mix':
            n = row['count'] + row['warm']
            expected = ['graphcrud', row['variant'], 'traffic', f'{n}_10_80_10_0']
        if path != expected + ['without_fine_grained_authorization']:
            raise ValueError(f"Wrong mgbench result path {path}")
    return node


if __name__ == "__main__":
    import sys
    from layout import Layout

    p = parse(sys.argv[1:])
    try:
        graph = Layout(p)
    except ValueError as exc:
        raise SystemExit(str(exc)) from exc
    print(json.dumps(dict(plan=asdict(p), active=p.active, max_vid=p.max_vid,
                          eid_budget=p.eid_budget, client_limit=p.connections-3,
                          measured_requests=2*sum(r["count"] for r in p.windows()),
                          first_degree=graph.degree(1), last_degree=graph.degree(p.active),
                          windows=2*sum(1 for r in p.windows())), indent=2))
