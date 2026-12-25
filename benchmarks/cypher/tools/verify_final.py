import csv

rows = list(csv.DictReader(open("raw/effects.csv")))


def key(r):
    return r["op"][10], r["parameters"]


last = {}
for r in sorted(rows, key=lambda r: int(r["ts"])):
    last[key(r)] = r
for r in rows:
    end = last[key(r)]
    exp = (
        end["expected"]
        if end["op"][:10] == r["op"][:10]
        else "[]"
        if r["op"].startswith("LdbcInsert")
        else "[1]"
    )
    r.update(
        last_op=end["op"], final_expected=exp, verified=int(exp == r["neo"] == r["pg"])
    )
with open("raw/effects-final.csv", "w") as f:
    w = csv.DictWriter(f, fieldnames=list(rows[0]))
    w.writeheader()
    w.writerows(rows)
print(
    "operations",
    len(rows),
    "unique targets",
    len(last),
    "matches",
    sum(x["verified"] for x in last.values()),
    "superseded",
    len(rows) - len(last),
)
if not all(x["verified"] for x in last.values()):
    raise SystemExit("Different write effects. See raw/effects-final.csv")
