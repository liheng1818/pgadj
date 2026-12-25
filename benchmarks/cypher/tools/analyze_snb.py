import csv
import json
import math
import statistics
import sys
from pathlib import Path


def quant(a, p=0.95):
    if not a:
        return 0
    return round(sorted(a)[math.ceil(len(a) * p) - 1], 3)


def metrics(r):
    return dict(
        n=len(r),
        run50=quant([a[3] for a in r], 0.5),
        run95=quant([a[3] for a in r]),
        p50=quant([a[2] - a[1] + a[3] for a in r], 0.5),
        p95=quant([a[2] - a[1] + a[3] for a in r]),
        p99=quant([a[2] - a[1] + a[3] for a in r], 0.99),
        late=sum(a[2] - a[1] > 1000 for a in r),
    )


def family(s):
    return (
        "IC"
        if s.startswith("LdbcQuery")
        else "IS"
        if s.startswith("LdbcShort")
        else "INS"
        if s.startswith("LdbcInsert")
        else "DEL"
    )


def analyze(folder):
    path = Path(folder)
    lines = csv.reader(next(path.glob("*results_log.csv")).open(), delimiter="|")
    head = next(lines)
    f = 1000 if "MICRO" in head[3] else 1e6 if "NANO" in head[3] else 1
    r = [(op, int(sc), int(ac), int(d) / f, int(oc)) for op, sc, ac, d, rc, oc in lines]
    t0 = min(a[1] for a in r)
    t1 = max(a[2] + a[3] for a in r)
    sch = max(a[1] for a in r)

    def subset(l):
        return [a for a in l if a[2] + a[3] >= lo and a[2] + a[3] < hi]

    def summarize(items):
        return {
            k: metrics(
                [a for a in items if family(a[0]) == k or a[0] == k or k == "ALL"]
            )
            for k in ["ALL", "IC", "IS", "INS", "DEL"]
            + sorted(set(a[0] for a in items))
        }

    w = []
    passes = 0
    warm = None
    end = None
    back = 0
    previous = 0
    for i in range(math.ceil((t1 - t0) / 20000)):
        lo = t0 + i * 20000
        hi = lo + 20000
        items = subset(r)
        due = [a for a in r if lo <= a[1] < hi]
        back += len(due) - len(items)
        v = dict(
            window=i + 1,
            due=len(due),
            backlog=back,
            delta=back - previous,
            ontime=round(sum(a[2] - a[1] <= 1000 for a in due) / max(len(due), 1), 4),
            ratio=round(len(items) / max(1, len(due)), 4),
            **metrics(items),
        )
        w.append(v)
        previous = back
        last = w[-3:]
        ratios = [b["ratio"] for b in last]
        p = [b["p95"] for b in last]
        good = (
            i >= 2
            and hi <= t1
            and all(
                b["n"] >= 100 and b["due"] > 0 and b["ontime"] >= 0.95 for b in last
            )
            and not all(b["delta"] > 0 for b in last)
            and statistics.pstdev(ratios) <= 0.1 * statistics.mean(ratios)
            and 0.95
            <= sum(b["n"] for b in last) / max(1, sum(b["due"] for b in last))
            <= 1.05
            and max(p) - min(p) <= 0.2 * statistics.median(p)
        )
        v["pass"] = int(good)
        passes = (passes + 1) if good else 0
        if passes == 2 and warm is None and i + 1 <= 15:
            warm = i + 1
        if (
            warm
            and not end
            and (i + 1 - warm) >= 6
            and hi <= t1
            and sum(b["n"] for b in w[warm:]) >= 1000
        ):
            end = i + 1
    with (path / "windows.csv").open("w") as fo:
        wr = csv.DictWriter(fo, fieldnames=w[0].keys())
        wr.writeheader()
        wr.writerows(w)
    status = (
        "OK"
        if warm and end and end - warm <= 18
        else "INSUFFICIENT"
        if warm
        else "UNSTABLE"
    )
    bad = metrics(r)["late"] > len(r) * 0.05
    if bad:
        status = "SCHEDULE_FAIL"
    lo = t0 + 20000 * (warm or 0)
    hi = t0 + 20000 * end if end else t1 + 1
    kept = subset(r)
    res = dict(
        status=status,
        elapsed=(t1 - t0) / 1000,
        drain=(t1 - sch) / 1000,
        throughput=len(r) * 1000 / (t1 - t0),
        warm=warm * 20 if warm else None,
        measured=(end - warm) * 20 if end else None,
        whole=summarize(r),
        selected=summarize(kept) if end else None,
    )
    (path / "summary.json").write_text(json.dumps(res, indent=1))
    print(
        path,
        status,
        len(r),
        round(res["elapsed"], 2),
        round(res["throughput"], 2),
        res["whole"]["ALL"],
    )


for f in sys.argv[1:]:
    analyze(f)
