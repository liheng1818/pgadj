"""Estimate first-use frontend + SPI preparation time in a private backend.
Do not advance the lazy result iterator. Clock excludes client calls and
function initialization. Never install instrumentation into shipped code."""
from pair import old_sql, session, templates, params, root, keys
from pathlib import Path
import json,random

db,c=session()
for side,source in enumerate((old_sql(),(root/"sql/pgadj_cypher--0.8.0.sql").read_text())):
    func = ["pg_temp.j_old","pgadj.cypher"][side]
    body = source.split("CREATE FUNCTION "+func+"(",1)[1].split("$pgadj_cy$")[1]
    head,tail = body.split("try:\n    return ")
    dispatch = tail.split("\n")[0]
    assert dispatch.endswith("params,'run')")
    code = head+"""
import time
if 'cache' in SD:
    SD['cache'].clear()
t=time.perf_counter_ns()
it="""+dispatch+"""
elapsed=time.perf_counter_ns()-t
assert hasattr(it,'__next__') and len(SD['cache'])==1
it.close()
return elapsed
"""
    c.execute(f"""create function pg_temp.prep{side}(g text,query text,params jsonb)
    returns bigint language plpython3u volatile strict set search_path=pg_catalog,pg_temp
    set standard_conforming_strings=on set timezone='UTC' set plan_cache_mode=auto as $probe$
    {code}
    $probe$""")
rounds=[]
for j in range(9):
    order=keys.copy()
    random.Random(8900+j).shuffle(order)
    row=[]
    for n,(k,i) in enumerate(order):
        first=(j+keys.index((k,i)))%2
        ns=[None,None]
        for side in [first,1-first]:
            c.execute(f"select pg_temp.prep{side}('sfadj',%s,%s)",(templates[k],params(k,i)))
            ns[side]=c.fetchone()[0]
        row.append([k,i,first,*ns])
    rounds.append(row)
    print("prepare",j,[round(sum(r[x] for r in row)/len(row)/1e3,2) for x in [3,4]])
Path("build/prepare.json").write_text(json.dumps(dict(warm=2,formal=7,rounds=rounds)))
db.close()
