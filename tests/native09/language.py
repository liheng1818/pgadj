"""Replay the frozen openCypher inventory through the unified C entry point."""
import collections
import gzip
import json
import math
from pathlib import Path
import sys
import psycopg2

here = Path(__file__).resolve().parent
def load(name):
    with gzip.open(here.parent / name, "rt") as f:
        return json.load(f)

def equal(a, b):
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if type(a) in (float, int) and type(b) in (float, int):
        if float in (type(a), type(b)):
            return math.isclose(a, b, rel_tol=1e-10, abs_tol=1e-12)
    return type(a) is type(b) and a == b

def matches(rows, item):
    expected = list(item["rows"])
    if item["ordered"]:
        return equal(rows, expected)
    for row in rows:
        for j, other in enumerate(expected):
            if equal(row, other):
                expected.pop(j)
                break
        else:
            return False
    return not expected

data = load("j11/inventory.json.gz")
baseline = load("l5/results/language.json.gz")["results"]
prior = {t["id"] for t in baseline if t["status"] == "pass"}
results = {}
conn = psycopg2.connect("")
try:
    c = conn.cursor()
    c.execute((here / "fixture.sql").read_text())
    c.execute("SET LOCAL statement_timeout='5s'")
    for i, item in enumerate(data["tests"]):
        if item["category"] != "execute":
            continue
        fields = ", ".join(f"c{j} {t}" for j,t in enumerate(item["types"]))
        c.execute("SAVEPOINT probe")
        try:
            c.execute(f"SELECT * FROM pgadj.cypher('demo',%s) AS t({fields})", (item["query"],))
            rows = c.fetchall()
            results[i] = "pass" if matches(rows, item) else "different " + repr(rows)[:200]
        except psycopg2.Error as exc:
            if conn.closed or exc.pgcode in ("XX000","53200","57014"):
                raise
            results[i] = "error " + str(exc.pgcode) + " " + str(exc.diag.message_primary)
        finally:
            if not conn.closed:
                c.execute("ROLLBACK TO probe; RELEASE probe")
finally:
    conn.rollback()
    conn.close()
counts = collections.Counter(v.split()[0] for v in results.values())
regressed = sorted(i for i in prior if results.get(i) != "pass")
print("openCypher", data["pin"], "total", len(data["tests"]), "executed", len(results),
      "excluded", len(data["tests"])-len(results), dict(counts), "lost", regressed[:12])
if len(sys.argv) > 1:
    Path(sys.argv[1]).write_text(json.dumps(results, ensure_ascii=False, indent=2)+"\n")
if set(results) != {t["id"] for t in baseline} or regressed or counts["different"] or counts["error"]:
    raise SystemExit(1)
