import csv
import glob
from pathlib import Path

from cpu_series import point


def ratio(start, end):
    rows = list(csv.DictReader(open("raw/system.csv")))
    if len(rows) < 2 or not rows[0]["used_us"] or not rows[0]["throttle_us"]:
        return ("", "", "")
    a, b = [point(rows, x) for x in [start, end]]

    def delta(k):
        return float(b[k]) - float(a[k])

    keys = [k for k in a if k.startswith("cpu")]
    total = sum(map(delta, keys))
    if total <= 0:
        return ("", "", "")
    steal = sum(delta(k) for k in keys if k.endswith("steal"))
    return (
        round(steal * 100 / total, 1),
        round(delta("used_us") / delta("ts") / 1e6, 2),
        round(delta("throttle_us") / delta("ts") / 1e6, 2),
    )


def allrows():
    for f in sorted(glob.glob("raw/lb-*.log")):
        starts = {}
        for line in open(f):
            t = line.split()
            if not t:
                continue
            if t[0] == "BEGIN":
                starts[t[1]] = int(t[2]) / 1000
            if t[0] != "END":
                continue
            base = t[1]
            e, p, c = Path(base).name.split("-")
            warm = int(t[3][5:])
            sec = int(t[4][7:])
            st = starts[base] + warm
            steal, cores, throttle = ratio(st, st + sec)
            ww = []
            for v in csv.DictReader(open(base + ".csv")):
                if v["window"].isdigit():
                    if (
                        v["op"] == "overall"
                        and warm < int(v["window"]) * int(v["ms"]) / 1000 <= warm + sec
                    ):
                        ww.append(int(v["n"]) * 1000 / int(v["ms"]))
                    continue
                n = int(v["n"])
                row = dict(
                    engine=e,
                    profile=p,
                    threads=int(c),
                    status=v["window"],
                    warm_s=warm,
                    sample_s=sec,
                    op=v["op"],
                    n=n,
                    ops_s=round(n / sec, 2) if sec else "",
                    rows=v["rows"],
                    bytes=v["bytes"],
                )
                for k, l in [
                    ("p50", 1),
                    ("p95", 200),
                    ("p99", 1000),
                    ("mean", 1),
                    ("max", 1),
                ]:
                    row[k + "_ms"] = int(v[k + "us"]) / 1000 if n >= l else ""
                row.update(
                    steal_pct=steal,
                    cores=cores,
                    throttled_s_per_s=throttle,
                    window_min=min(ww, default=0),
                    window_max=max(ww, default=0),
                )
                yield row


if __name__ == "__main__":
    rows = list(allrows())
    if rows:
        with open("raw/linkbench.csv", "w") as f:
            csvout = csv.DictWriter(f, fieldnames=list(rows[0]))
            csvout.writeheader()
            csvout.writerows(rows)
        for r in rows:
            if r["op"] == "overall":
                print(
                    *(
                        r[x]
                        for x in "engine profile threads status warm_s sample_s n ops_s p50_ms p95_ms p99_ms steal_pct".split()
                    )
                )
