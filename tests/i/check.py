from load import connect
import os, sys, json, re, hashlib, random, time
from pathlib import Path
from itertools import groupby
from statistics import median, mean

assert __debug__
cases = json.load(open("cases.json"))
ref = json.load(open("neo-answers.json"))
templates = {k: Path("../h/queries/" + k + ".cypher").read_text() for k in cases}
assert len(cases) == 33 and all(len(x) == 5 for x in cases.values())


def params(k, i):
    p = cases[k][i].copy()
    if k.startswith("IC"):
        p = {re.sub("Q[0-9]+(StartNode|EndNode)?$", "", a): v for a, v in p.items()}
        if "durationDays" in p:
            p["endDate"] = p["startDate"] + p["durationDays"] * 86400000
    if k.startswith("IS"):
        p = {"personId" if int(k[2:]) <= 3 else "messageId": next(v for a, v in p.items() if a != "limit")}
    return json.dumps(p)


def canonical(k, rows):
    if k.startswith("G"):
        if int(k[1:]) in (1, 2, 3, 4, 5, 9, 11):
            assert len(rows) == 1 and len(rows[0]) == 1
            return rows[0][0]
        return sorted(x[0] for x in rows)
    if k == "IS4":
        return [r[::-1] for r in rows]
    if k == "IC13" and not rows:
        return [[-1]]
    if k == "IC1":
        for r in rows:
            for i in (8, 9, 11, 12):
                r[i] = sorted(r[i] or [])
    if k == "IC12":
        for r in rows:
            r[3] = sorted(r[3])
    if k in ("IS7", "IC14"):
        return [
            x
            for _, grp in groupby(rows, lambda r: (r[2], r[3]) if k == "IS7" else r[1])
            for x in sorted(grp)
        ]
    return rows


def digest(v):
    return hashlib.sha256(
        json.dumps(v, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()
    ).hexdigest()


def session():
    db, c = connect()
    c.execute(
        "set temp_tablespaces='';set statement_timeout='45s';set pgadj.enable_vm=on;set pgadj.dense_layout=direct;select pgadj.address(1,'C32')"
    )
    c.execute("prepare i_run(text,jsonb) as select * from pgadj.cypher('sfadj',$1,$2)")
    return db, c


def diagnostic(c, k, i, actual):
    c.execute("select pgadj.cypher_plan('sfadj',%s,%s,%s)", (templates[k], params(k, i), actual))
    return c.fetchone()[0]


def sample(c, k, i, cols):
    arg = (templates[k], params(k, i))
    t = time.perf_counter_ns()
    c.execute("execute i_run(%s,%s)", arg)
    rows = [[a[x] for x in cols] for (a,) in c.fetchall()]
    dt = time.perf_counter_ns() - t
    val = canonical(k, rows)
    expected = ref[k + "-" + str(i)]
    if digest(val) != digest(expected):
        raise AssertionError((k, i, str(val)[:250], str(expected)[:250]))
    return [k, i, dt, digest(val)]


if __name__ == "__main__":
    db, c = session()
    args = sys.argv[1:]
    mode = args.pop(0) if args else "probe"
    keys = args or list(cases)
    bad = []
    if mode in ("probe", "check", "plans"):
        allplans = {}
        for k in keys:
            samples = []
            for i in range(5 if mode != "probe" else 1):
                try:
                    z = diagnostic(c, k, i, mode == "plans")
                    if i == 0 or mode == "plans":
                        allplans[k + "-" + str(i)] = z
                    if mode != "plans":
                        samples.append(sample(c, k, i, z["columns"]))
                except Exception as ex:
                    print("FAIL", k, i, str(ex)[:540], flush=True)
                    bad.append(k)
                    break
            else:
                print("PASS", k, " ".join(str(round(s[2] / 1e6, 2)) for s in samples), flush=True)
        Path("build/" + mode + ".json").write_text(json.dumps(allplans, ensure_ascii=False, indent=1))
        assert not bad, bad
    elif mode == "bench":
        cols = {k: diagnostic(c, k, 0, False)["columns"] for k in keys}
        warm = 3
        formal = 7
        data = []
        for j in range(warm + formal):
            order = [(k, i) for k in keys for i in range(5)]
            random.Random(65000 + j).shuffle(order)
            data.append([sample(c, k, i, cols[k]) for k, i in order])
            print(j, sum(s[2] for s in data[-1]) / 1e9, flush=True)
            Path("build/hot.json").write_text(json.dumps(dict(warm=warm, formal=formal, samples=data)))
    else:
        raise ValueError(mode)
