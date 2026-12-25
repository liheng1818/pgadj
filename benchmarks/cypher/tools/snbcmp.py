import collections
import csv
import statistics


def group(s):
    return (
        "IC"
        if s.startswith("LdbcQuery")
        else "IS"
        if s.startswith("LdbcShort")
        else "INS"
        if s.startswith("LdbcInsert")
        else "DEL"
    )


def get(e):
    d = collections.defaultdict(list)
    for x in list(
        csv.reader(open("raw/snb-" + e + "/LDBC-SNB-results_log.csv"), delimiter="|")
    )[1:]:
        d[x[0]].append((int(x[5]), int(x[3]) / 1000, int(x[4]), int(x[2]) - int(x[1])))
    return d


pg = get("pg")
neo = get("neo")


def pct(r, p=0.95):
    import math

    return sorted(r)[math.ceil(len(r) * p) - 1]


def single(rs):
    a = [x[1] for x in rs]
    return [
        len(a),
        round(statistics.median(a), 3) if a else "",
        round(pct(a), 3) if len(a) >= 200 else "",
        round(sum(a) / 1000, 3),
        sum(x[3] > 1000 for x in rs),
        sum(x[2] for x in rs),
    ]


def key(rs):
    return collections.Counter((t, x) for t, d, x, q in rs if t != -1)


with open("raw/snb-types.csv", "w") as f:
    w = csv.writer(f)
    w.writerow(
        ["type"]
        + [
            e + "_" + a
            for e in ("pg", "neo")
            for a in ["n", "median_ms", "p95_ms", "sum_s", "late", "result_codes_sum"]
        ]
        + ["common_time_and_result_count", "pg_only", "neo_only"]
    )
    for k in ["IC", "IS", "INS", "DEL"] + sorted(set(pg) | set(neo)):
        p, n = [
            [x for op, rs in data.items() if group(op) == k or k == op for x in rs]
            for data in (pg, neo)
        ]
        a, b = key(p), key(n)
        w.writerow(
            [
                k,
                *single(p),
                *single(n),
                sum((a & b).values()),
                sum((a - b).values()),
                sum((b - a).values()),
            ]
        )
for e, data in [("pg", pg), ("neo", neo)]:
    s = sorted(
        [
            (sum(x[1] for x in values) / 1000, k, len(values))
            for k, values in data.items()
        ],
        reverse=True,
    )
    print(e, round(sum(x[0] for x in s), 2), [(k, n, round(v, 2)) for v, k, n in s[:5]])
