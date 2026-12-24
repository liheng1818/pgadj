from load import connect
from pathlib import Path
import json

db, c = connect()


def q(s, p=None):
    c.execute(s, p)
    return c.fetchall() if c.description else []


q("select pgadj.address(1,'C32')")
q("set pgadj.enable_vm=on;set statement_timeout='60s'")
tests = {}


def plans(node):
    yield node
    for p in node.get("Plans", []):
        yield from plans(p)


for mode in [-1, 1, 2, 3, 0]:
    q("set pgadj.enable_reach_path=" + ("off" if mode < 0 else "on"))
    q("set pgadj.force_reach=" + str(max(0, mode)))
    statement = """select u,array_agg(x order by x) from unnest(array[1,17,19,1]::bigint[]) seed(u)
       cross join lateral pgadj.reach('sfadj',array[u],1,2,2,9892,37,92) x group by u"""
    z = q(statement)
    if mode < 0:
        ref = z
    else:
        assert z == ref
    plan = q("explain(analyze,timing off,format json) " + statement)[0][0][0]["Plan"]
    nodes = [p for p in plans(plan) if p.get("Custom Plan Provider") == "PgAdjDistinct"]
    assert bool(nodes) == (mode != -1), plan
    tests[mode] = nodes
    print(mode, [p["Scans"] for p in nodes])
q("set pgadj.force_reach=1")
plan = q(
    "explain(analyze,timing off,format json) select * from pgadj.reach('sfadj',array[1::bigint],1,2,5) limit 1"
)[0][0][0]["Plan"]
assert plan["Plans"][0]["Rows pulled"] == 1
tests["limit"] = plan
assert q("select * from pgadj.reach('sfadj',array[]::bigint[],1,2,3)") == []
assert q("select * from pgadj.reach('sfadj',null,1,2,3)") == []
assert q("select * from pgadj.all_shortest('sfadj',1,1,1)") == [([1],)]
a = q("select * from pgadj.all_shortest('sfadj',1,2,1)")
assert a and all(
    len(x[0]) == q("select pgadj.shortest_distance('sfadj',1,2,'BOTH',1)")[0][0] + 1 for x in a[:1]
)
assert q("select count(*) from pgadj.two_hop('sfadj',1,1,2,1,2)") == q(
    "select count(*) from pgadj.walk('sfadj',1,'BOTH',1) a cross join lateral pgadj.walk('sfadj',a.neighbor,'BOTH',1) b where a.eid<>b.eid"
)
Path("results/gate.json").write_text(json.dumps(tests, indent=1) + "\n")
print("PASS")
