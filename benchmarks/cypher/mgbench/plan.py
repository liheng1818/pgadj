"""Workload selection, sample counts and crossover order."""
from pathlib import Path

SCENARIOS = "demo NR ER RC RL NU EU EM1 NC EC EM0 ED ND hot mix".split()
VENDORS = ("pgadj", "neo4j")


def selection(names):
    unknown = set(names) - set(SCENARIOS)
    if unknown:
        raise ValueError(f"unknown scenarios {sorted(unknown)}, choose from {SCENARIOS}")
    return [op for op in SCENARIOS if op in names] if names else SCENARIOS.copy()


def windows(mode, names=()):
    if mode not in ("smoke", "compare"):
        raise ValueError(f"unexpected mode {mode}")
    chosen = selection(names)
    for rep in range(1 if mode == "smoke" else 2):
        for i, op in enumerate(SCENARIOS):
            if op not in chosen:
                continue
            for w, workers in enumerate([1, 4]):
                if mode == "smoke":
                    if workers == 1:
                        continue
                    warm, count = 12, 64
                elif op in ("demo", "NR", "ER", "RC", "RL"):
                    warm, count = 500, 3200
                elif op == "mix":
                    warm, count = 400, 2000
                else:
                    warm, count = 120, 500
                order = VENDORS if (i+w+rep) % 2 == 0 else VENDORS[::-1]
                yield dict(op=op, rep=rep, workers=workers, slot=2*rep+w,
                           warm=warm, count=count, order=order)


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
        expected = ['graphcrud', 'default', 'crud', op]
        if op == 'demo':
            expected = ['demo', 'default', 'test', 'get_node_by_id']
        elif op == 'mix':
            n = row['count'] + row['warm']
            expected = ['graphcrud', 'default', 'traffic', f'{n}_10_80_10_0']
        if path != expected + ['without_fine_grained_authorization']:
            raise ValueError(f"Wrong mgbench result path {path}")
    return node
