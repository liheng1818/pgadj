"""Execute from a temporary tests/l5 directory with tests/i on PYTHONPATH."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import random
import sys
import time

from check import canonical, connect, digest, params, ref, templates

assert __debug__
engine = sys.argv[1]
assert engine in ("pg09", "l5", "block", "legacy09")
op = sys.argv[2] if len(sys.argv) > 2 else "bench"
assert op in ("probe", "bench","paired_i")
keys = [f"{group}{i+1}" for group, n in (("IS",7),("IC",14),("G",12)) for i in range(n)]
layout = dict(zip(keys[:21], ("ttittiti itiiitt itti it itt ititt itiittb itiiitttlltcc "
    "ittiti ittiii ti ti ti ittiitib ittiit ittiti ittitt ittti ittli i ad").split(), strict=True))
layout.update({k: "b" if k == "G9" else "i" for k in keys[21:]})
types = dict(i="bigint", t="text", b="boolean", l="text[]", c="pgadj.text_int_text[]",
             a="bigint[]", d="float8")
pairs = [(k,i) for k in keys for i in range(5)]
assert set(keys) == set(templates) and len(pairs) == 165
arguments = {(k,i): json.loads(params(k,i)) for k,i in pairs}
data = dict(engine=engine, warm=3, formal=7, rounds=[], affinity=sorted(os.sched_getaffinity(0)),
            queries={k:hashlib.sha256(templates[k].encode()).hexdigest() for k in keys},
            inputs=digest([arguments[p] for p in pairs]))
assert data["affinity"] == [0,1]
out = Path("results")
if os.environ.get("PGADJ_READ_RECHECK"):
    run_id = os.environ["PGADJ_READ_RECHECK"]
    assert engine=="pg09" and op=="bench" and run_id in ("H1","H2","I2")
    out /= run_id
    out.mkdir(exist_ok=True)
plans = {}
if engine != "block":
    from psycopg2.extras import register_composite
    import psycopg2
    db,c = connect()
    c.execute("load 'pgadj';set temp_tablespaces='';set statement_timeout='120s';"
              "set pgadj.enable_vm=on;set pgadj.dense_layout=direct")
    c.execute("select extname,extversion from pg_extension order by 1")
    assert c.fetchall() == [("pgadj", "0.8.0" if engine == "l5" else "0.9.0"), ("plpgsql","1.0")]
    register_composite("pgadj.text_int_text",db)
    data["driver"] = psycopg2.__version__
    settings = data["settings"] = {}
    for name in ("server_version","shared_buffers","work_mem","max_parallel_workers_per_gather",
                 "jit","pgadj.enable_vm","pgadj.dense_layout","fsync","temp_tablespaces",
                 "synchronous_commit","full_page_writes","wal_compression","pgadj.enable_graph_costs"):
        c.execute("show "+name)
        settings[name] = c.fetchone()[0]
    c.execute("select (select count(*) from vertex), (select count(*) from e)")
    assert c.fetchone() == (3181724,17256038)
    unified = engine == "pg09"
    fn = "cypher" if unified else "cypher_native"
    signature = "jsonb" if unified else "text[],bigint[],text[],text[]"
    slots = "$1" if unified else "$1,$2,$3,$4"
    # L5 exposed the bounded GraphExpand path through its single-parameter
    # overload. Use that existing public entry point for the 1..N distinct
    # endpoint workloads rather than its generic trail enumerator.
    bounded = set(keys[21:26]) if engine=="l5" else set()
    statements = {}
    for k in keys:
        cols = ",".join(f"c{j} {types[t]}" for j,t in enumerate(layout[k]))
        sig,bind = ("bigint","$1") if k in bounded else (signature,slots)
        cypher = templates[k]
        if engine == "l5" and k == "G9":
            # L5 binds pattern predicates but not the braced MATCH syntax.
            cypher = cypher.replace("EXISTS { MATCH (u)-[:KNOWS]-(v) }", "EXISTS((u)-[:KNOWS]-(v))")
            data["executed_G9"] = cypher
        c.execute(f"prepare q{k}({sig}) as select * from pgadj.{fn}('sfadj',"
                  + "$cy$" + cypher + f"$cy$,{bind}) as res({cols})")
        statements[k] = f"execute q{k}(" + ("%s" if unified or k in bounded else "%s,%s,%s,%s") + ")"
    data["single_argument_expand"] = sorted(bounded)

    def execute(k,i,explain=False):
        p = arguments[k,i]
        if k in bounded:
            a = (p["u"],)
        elif unified:
            a = (json.dumps(p),)
        else:
            ns = [n for n in p if type(p[n]) is int]
            ts = [n for n in p if type(p[n]) is str]
            assert len(ns)+len(ts) == len(p)
            a = (ns,[p[n] for n in ns],ts,[p[n] for n in ts])
        if explain:
            c.execute("explain (analyze,format json,timing off,buffers) "+statements[k],a)
            plan = c.fetchone()[0][0]["Plan"]
            if k in bounded:
                assert '"Custom Plan Provider": "GraphExpand"' in json.dumps(plan)
            else:
                assert plan["Custom Plan Provider"] == "GraphExpandPipeline" and plan["Actual Loops"]==1
                assert plan["Results"] == plan["Actual Rows"]
            return plan
        start = time.perf_counter_ns()
        c.execute(statements[k],a)
        rows = [list(r) for r in c.fetchall()]
        return rows,time.perf_counter_ns()-start
else:
    import neo4j
    db = neo4j.GraphDatabase.driver("bolt://127.0.0.1:7764",auth=None,notifications_min_severity="OFF")
    s = db.session(database="neo4j")
    data["driver"] = neo4j.__version__
    data["store"] = s.run("show database neo4j yield store return store").single(strict=True)[0]
    assert data["store"].startswith("block-")
    data["server"] = s.run("call dbms.components() yield name, versions return name, versions").data()
    assert s.run("MATCH (v) RETURN count(v)").single(strict=True)[0] == 3181724
    assert s.run("MATCH ()-[e]->() RETURN count(e)").single(strict=True)[0] == 17256038

    if op == "probe":
        # Match the two PG partial property indexes before any timed round.
        for statement in (
            "CREATE RANGE INDEX member_date IF NOT EXISTS FOR ()-[r:HAS_MEMBER]-() ON (r.joinDate)",
            "CREATE RANGE INDEX msg_by_time IF NOT EXISTS FOR (m:Message) ON (m.creationDate,m.id)",
        ):
            s.run(statement).consume()
        s.run("CALL db.awaitIndexes(240)").consume()
    if op == "bench":
        data["indexes"] = s.run(
            "SHOW INDEXES YIELD name,state,type,labelsOrTypes,properties "
            "RETURN name,state,type,labelsOrTypes,properties ORDER BY name").data()
        assert {i["name"] for i in data["indexes"] if i["state"]=="ONLINE"} >= {"member_date","msg_by_time"}
        print("Block property indexes online",flush=True)

    def execute(k,i):
        q,p = templates[k],arguments[k,i]
        start = time.perf_counter_ns()
        rows = s.run(q,p).values()
        return rows,time.perf_counter_ns()-start

def checked(k,i):
    rows,ns = execute(k,i)
    value = canonical(k, rows)
    h = digest(value)
    expected = ref[f"{k}-{i}"]
    if h != digest(expected):
        raise AssertionError((k,i,str(value)[:320],str(expected)[:320]))
    return [k,i,ns,h,len(rows)]

print(engine,op,data.get("settings",data.get("store")),flush=True)
if op=="paired_i":
    assert engine=="pg09"
    from i.controls import run
    run(c,checked,execute,out)
elif op == "probe":
    for k in keys:
        try:
            results = [checked(k,i) for i in range(5)]
            print("PASS", k, [r[-1] for r in results], round(sum(r[2] for r in results)/1e6,2),flush=True)
        except Exception as e:
            print("FAIL",k,str(e)[:560],flush=True)
            if engine != "block" and db.closed:
                raise
            plans[k] = str(e)
    assert not plans, list(plans)
else:
    for j in range(data["warm"]+data["formal"]):
        order = pairs.copy()
        random.Random(82700+j).shuffle(order)
        samples = [checked(k,i) for k,i in order]
        data["rounds"].append(samples)
        (out/(engine+"-reads.json")).write_text(json.dumps(data))
        print("warm" if j<data["warm"] else "hot",j+1,len(samples),
              round(sum(x[2] for x in samples)/1e9,3),flush=True)
    if engine != "block":
        for k,i in pairs:
            plans[f"{k}-{i}"] = execute(k,i,True)
        with gzip.open(out/(engine+"-plans.json.gz"),"wt") as f:
            json.dump(plans,f)
    else:
        for k in keys:
            plans[k] = s.run("EXPLAIN "+templates[k],arguments[k,0]).consume().plan
        with gzip.open(out/"block-plans.json.gz","wt") as f:
            json.dump(plans,f)
if engine == "block":
    s.close()
db.close()
