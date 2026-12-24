"""Offline replay of H phase gates and timings, including both result encodings."""

import json, csv
from pathlib import Path
from collections import defaultdict
from statistics import mean, median

assert __debug__
R = Path("results")


def read(key):
    return json.loads((R / (key + ".json")).read_text())


def write(key, rows):
    with (R / (key + ".csv")).open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


cases = read("cases")
controls = ["IS1", "IS3", "IC1", "IC11"]
order = controls + ["IC13"] + ["G" + str(i) for i in range(1, 13) if i != 8]
g8 = read("../../g8/results/cases")
assert set(order) == set(cases) and sum(map(len, cases.values())) == 116
assert set(read("unbound")) == set(read("grammar")) - set(cases) and len(read("grammar")) == 33
assert read("smoke")["distance_cases"] == 1152
assert all(cases[k] == g8[k] for k in controls)


def parse(key):
    d = read(key)
    typed = key not in ("initial", "batched")
    arms = ["cypher"] + (["typed"] if typed else [])
    expected = sorted(
        (k, i, a)
        for k, items in cases.items()
        for i in range(len(items))
        for a in arms + (["sql"] if k in controls else [])
    )
    assert len(d["samples"]) == 28 and d["warm"] == 8 and d["formal"] == 20
    times = defaultdict(list)
    for j, rows in enumerate(d["samples"]):
        assert sorted((k, i, a) for k, i, a, _, _ in rows) == expected
        sequence = defaultdict(list)
        for k, i, a, t, h in rows:
            assert h == cases[k][i]["hash"] and t > 0
            if j >= d["warm"]:
                times[k, i, a].append(t / 1e6)
            sequence[k, i].append(a)
        if j % 2:
            assert all(v == prev[k][::-1] for k, v in sequence.items())
        prev = sequence
    assert all(len(v) == 20 for v in times.values())
    return {k: median(v) for k, v in times.items()}


hot = parse("hot")
before = parse("initial")
middle = parse("batched")
pilot = parse("typed-pilot")
neo = read("../../ldbcprops/results/neo")
assert neo["meta"]["store"] == "block-block-1.1"
times = defaultdict(list)
for k in controls:
    src = Path("queries/" + k + ".cypher").read_text()
    assert neo["meta"]["queries"][k].split() == ["CYPHER", "5"] + src.split()
for group in neo["rounds"]:
    for k, i, ns, n, h in group["obs"]:
        if k in controls:
            assert (h, n) == (cases[k][i]["hash"], cases[k][i]["rows"])
            if group["phase"] == "main":
                times[k, i].append(ns / 1e6)
assert len(times) == 56 and all(len(v) == 16 for v in times.values())
summary = []
details = []
for k in order:
    rows = []
    for i, x in enumerate(cases[k]):
        z = dict(
            initial_ms=before[k, i, "cypher"],
            batched_ms=middle[k, i, "cypher"],
            pilot_ms=pilot[k, i, "cypher"],
            cypher_ms=hot[k, i, "cypher"],
            typed_ms=hot[k, i, "typed"],
            sql_ms=hot.get((k, i, "sql"), ""),
            block_ms=median(times[k, i]) if k in controls else "",
        )
        rows.append(z)
        details.append(
            dict(query=k, case=i + 1, params=json.dumps(x["args"], ensure_ascii=False), rows=x["rows"], **z)
        )
    agg = {a: mean(r[a] for r in rows) if rows[0][a] != "" else "" for a in rows[0]}
    summary.append(
        dict(query=k, inputs=len(rows), **agg, saved_pct=100 * (1 - agg["cypher_ms"] / agg["initial_ms"]))
    )
write("summary", summary)
write("inputs", details)
plans = read("plans")
assert len(plans) == 16
assert all(len(plans[k]) == len(cases[k]) for k in cases)
for k, group in plans.items():
    for p in group:
        assert "pgadj." in p["sql"]
        if k == "IC1":
            assert "pgadj candidates" in str(p["physical"]) and p["sql"].count("pgadj.expand_project(") == 2
        if k == "IC11":
            assert "CandidateSemiJoin" in str(p["operators"]) and "bfs_candidates" in str(p["physical"])
assert "pgadj candidates" in str(read("diagnostic")["IC11"]["physical"])
assert "pgadj candidates" not in str(read("diagnostic")["IC1"]["physical"])
for key in ["smoke", "g8", "initial", "batched", "typed-pilot", "bench"]:
    assert "Bad checksums:  0" in (R / ("checksums-" + key + ".txt")).read_text()
print("Checks passed. Final timed requests:", sum(len(t) for t in read("hot")["samples"][8:]))
for k in summary:
    print(
        k["query"],
        " ".join(
            f"{k[x]:.3f}" if k[x] != "" else "-"
            for x in ("initial_ms", "cypher_ms", "typed_ms", "sql_ms", "block_ms")
        ),
    )
