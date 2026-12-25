"""Paired G1-G5 hot controls on one unchanged graph. Run before the writes."""
import json
import os
from pathlib import Path
import random
import time

from check import connect, params, templates, ref

assert __debug__ and sorted(os.sched_getaffinity(0)) == [0, 1]
db, c = connect()
c.execute("load 'pgadj';set temp_tablespaces='';set statement_timeout='120s';"
          "set pgadj.enable_vm=on;set pgadj.dense_layout=direct")
variants = {"scalar":(0,0), "batch":(1,0), "fusion":(0,1), "both":(1,1), "unsorted":(1,1), "cursor":(1,1)}
names = [f"G{i}" for i in range(1,6)]
pairs = [(k,i) for k in names for i in range(5)]
inputs = {}
for k in names:
    for method, fn, typ in [("p","cypher","jsonb"),("c","cypher_native","bigint")]:
        c.execute(f"prepare {method}{k}({typ}) as select * from pgadj.{fn}("
                  + "'sfadj',$src$"+templates[k]+"$src$,$1) as t(n bigint)")
    for i in range(5):
        p = params(k,i)
        inputs[k,i] = {"p":(p,), "c":(json.loads(p)["u"],)}

def select_mode(mode):
    batch, fusion = variants[mode]
    c.execute("set pgadj.enable_sorted_routes=%s",(mode!="unsorted",))
    c.execute("set pgadj.enable_endpoint_batches=%s;set pgadj.enable_distinct_fusion=%s",
              (bool(batch),bool(fusion)))

samples = []
for j in range(10):
    rng = random.Random(89171+j)
    order = pairs.copy()
    rng.shuffle(order)
    for k,i in order:
        modes = list(variants)
        rng.shuffle(modes)
        for mode in modes:
            select_mode(mode)
            method = "c" if mode=="cursor" else "p"
            sql = f"execute {method}{k}(%s)"
            a = inputs[k,i][method]
            start = time.perf_counter_ns()
            c.execute(sql,a)
            rows = c.fetchall()
            ns = time.perf_counter_ns()-start
            assert rows == [(ref[f"{k}-{i}"],)], (k,i,mode,rows)
            samples.append([j,k,i,mode,ns,rows[0][0]])
    print(j+1, len(samples),flush=True)
plans = {}
for mode in variants:
    select_mode(mode)
    method = "c" if mode=="cursor" else "p"
    for k,i in pairs:
        c.execute(f"explain (analyze,format json,timing off,buffers) execute {method}{k}(%s)",
                  inputs[k,i][method])
        plans[f"{mode}-{k}-{i}"] = c.fetchone()[0][0]["Plan"]
Path("results/paired.json").write_text(json.dumps(dict(samples=samples, plans=plans)))
db.close()
