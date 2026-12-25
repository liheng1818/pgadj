"""Describe the actual LinkBench request mix and initial edge coverage.
Usage: python diagnostics/workload.py PATH_TO_CASE. No database connection.
"""

import collections
import csv
import json
import sys
from pathlib import Path

import duckdb

# For this adapter and this pinned LinkBench release deleteLink(expunge=false)
# is a visibility SET. Physical DELETE requests take the exclusive gate.
EXCLUSIVE = {"addnode", "deletenode", "addlink", "updatelink"}
SHARED = {"updatenode", "deletelink"}


def classify(rows):
    groups = []
    for engine, n in sorted(
        {(r["engine"], r["threads"]) for r in rows if r["profile"] == "mix"}
    ):
        selected = {
            r["op"]: r
            for r in rows
            if r["engine"] == engine and r["threads"] == n and r["profile"] == "mix"
        }
        if "overall" not in selected:
            continue
        for label, ops in [
            ("exclusive_shape", EXCLUSIVE),
            ("shared_shape", SHARED),
            ("write", SHARED | EXCLUSIVE),
        ]:
            group = [r for op, r in selected.items() if op in ops]
            count = sum(int(r["n"]) for r in group)
            elapsed = int(selected["overall"]["sample_s"])
            if not count or not elapsed:
                continue
            groups.append(
                dict(
                    engine=engine,
                    threads=int(n),
                    shape=label,
                    status=selected["overall"]["status"],
                    requests=count,
                    ops_s=count / elapsed,
                    mean_ms=sum(float(r["mean_ms"]) * int(r["n"]) for r in group)
                    / count,
                )
            )
    return groups


def coverage(case):
    keys = {}
    all_keys = set()
    for file in sorted((case / "raw").glob("*.changed")):
        edges = set()
        for row in file.read_text().splitlines():
            fields = row.split()
            if len(fields) == 3:
                edges.add(tuple(map(int, fields)))
        if edges:
            keys[file.name] = edges
            all_keys.update(edges)
    if not all_keys:
        return []
    connection = duckdb.connect(config={"threads": 1, "memory_limit": "320MB"})
    connection.execute(
        "create table keys as select unnest(?) as src,unnest(?) as kind,unnest(?) as dst",
        list(map(list, zip(*all_keys))),
    )
    present = set(
        connection.execute(
            """select distinct src,kind,dst from keys join
 read_csv(?,delim='\t',header=false,columns={'a':'BIGINT','k':'BIGINT','b':'BIGINT','vis':'BIGINT','ver':'BIGINT','ts':'BIGINT','d':'VARCHAR'})
 on src=a and kind+123456789=k and dst=b""",
            [str(case / "work/edges.tsv")],
        ).fetchall()
    )
    connection.close()
    result = []
    for name, edges in keys.items():
        degree = collections.Counter(j for a, k, b in edges for j in {a, b})
        result.append(
            dict(
                file=name,
                unique_edges=len(edges),
                self_loops=sum(a == b for a, k, b in edges),
                initially_present=len(edges & present),
                distinct_endpoints=len(degree),
                max_edges_at_endpoint=max(degree.values()),
            )
        )
    return result


if __name__ == "__main__":
    root = Path(sys.argv[1])
    with (root / "raw/linkbench.csv").open() as stream:
        usage = classify(list(csv.DictReader(stream)))
    print(json.dumps(dict(mix=usage, keys_including_warmup=coverage(root)), indent=2))
