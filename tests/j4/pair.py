"""Run inside the private SF1 cluster via tests/i/run.sh /.../j4/pair.py.
One connection, two independent PL/Python caches, alternating order within
each input. No plan explanations or checksums in the timed interval."""
import gzip
import json
import random
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path.cwd()))
from check import session, cases, templates, params, ref, canonical, digest

here = Path(__file__).resolve().parent
root = here.parent.parent
assert __debug__


def old_sql():
    # Restore the actual old program in pg_temp, with the exact same entry
    # wrappers and dispatch used at 575b70a. No fallback in the shipped extension.
    base = root / "cypher"
    directory = here / "reference"
    paths = [base / "bind.py", base / "batch.py"] + [
        directory / (s + ".py") for s in ("planner", "runtime", "snb")
    ]
    text = "\n".join(x.read_text() for x in paths) + "\n"
    new = (base.parent / "sql/pgadj_cypher--0.8.0.sql").read_text()
    first = new.index("CREATE FUNCTION pgadj.cypher(")
    body = new[first:]
    start = body.index("exec(") + 5
    end = body.index(",namespace)", start)
    assert body.count(body[start:end]) == 3
    return body.replace(body[start:end], repr(text)).replace("FUNCTION pgadj.cypher", "FUNCTION pg_temp.j_old")


def explain(side, q, payload):
    name = ["pg_temp.j_old_plan", "pgadj.cypher_plan"][side]
    c.execute(f"select {name}('sfadj',%s,%s,false)", (q,payload))
    return c.fetchone()[0]


def shape(n):
    return [n.get(k) for k in ("Node Type","Custom Plan Provider","Relation Name",
            "Index Name","Function Name","Join Type","Strategy")] + [
                [shape(z) for z in n.get("Plans",[])]
            ]


def invoke(side, k, i, q, cols, payload):
    sql = ("execute j_old(%s,%s)", "execute i_run(%s,%s)")[side]
    start = time.perf_counter_ns()
    c.execute(sql, (q, payload))
    rows = [[r[a] for a in cols] for (r,) in c.fetchall()]
    ns = time.perf_counter_ns() - start
    h = digest(canonical(k,rows))
    assert h == expected[k,i], (side,k,i,h,expected[k,i])
    return ns, h


keys = [(k,i) for k in cases for i in range(5)]
if __name__ == "__main__":
    db,c = session()
    c.execute(old_sql())
    c.execute("prepare j_old(text,jsonb) as select * from pg_temp.j_old('sfadj',$1,$2)")
    settings = {}
    for name in ("server_version","shared_buffers","work_mem","jit","max_parallel_workers_per_gather",
                 "pgadj.enable_vm","pgadj.dense_layout","temp_tablespaces","fsync"):
        c.execute("show "+name)
        settings[name] = c.fetchone()[0]
    print(settings)
    cols = {}
    plans = {}
    prior = json.loads((here.parent/"j/results/plans.json").read_text())
    expected = {(k,i):digest(ref[f"{k}-{i}"]) for k,i in keys}
    ordinal = {key:n for n,key in enumerate(keys)}
    for k,i in keys:
        t = f"{k}-{i}"
        q, payload = templates[k], params(k,i)
        old,new = [explain(s,q,payload) for s in (0,1)]
        assert "binder" not in old and new["binder"] == "age-pgadj-c"
        assert new["bound_now"] == old["parsed_now"] == (i == 0), t
        for attr in ("sql", "columns", "operators", "parameters"):
            assert old[attr] == new[attr] == prior[t][attr], (t,attr)
        assert shape(old["physical"]["Plan"]) == shape(new["physical"]["Plan"]), t
        cols[k] = old["columns"]
        plans[t] = [old,new]
    with gzip.open("build/paired-plans.json.gz","wt") as stream:
        json.dump(plans,stream,separators=(",",":"))
    print("J4-F matched compiled plans and physical shapes",len(plans))

    out = dict(settings=settings, warm=3, formal=7, uncached=3, rounds=[])
    for j in range(out["warm"] + out["formal"] + out["uncached"]):
        # Unique harmless suffixes force an SPI cache miss in both functions;
        # database pages stay warm. These rounds are never mixed into hot samples.
        miss = j >= out["warm"] + out["formal"]
        order = keys.copy()
        random.Random(65000+j).shuffle(order)
        rows = []
        for k,i in order:
            q = templates[k] + (f"\n/* first use {j}-{i} */" if miss else "")
            first = (ordinal[k,i]+j)%2
            times = [None,None]
            for side in (first,1-first):
                times[side],h = invoke(side,k,i,q,cols[k],params(k,i))
            rows.append([k,i,first,*times,h])
        out["rounds"].append(rows)
        Path("build/paired.json").write_text(json.dumps(out))
        print(j, "first use" if miss else "warmup" if j < out["warm"] else "hot",
              [round(sum(r[n] for r in rows)/1e9,3) for n in (3,4)])
    db.close()
