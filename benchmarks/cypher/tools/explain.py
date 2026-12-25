import json
import os
from pathlib import Path

import neo4j

db = neo4j.GraphDatabase.driver(os.environ["BOLT_URL"], auth=None)
out = []
with open("work/edges.tsv") as edges:
    self_key = next(
        int(a)
        for a, k, b, _ in (line.split("\t", 3) for line in edges)
        if a == b and k == "123456789"
    )
with db.session(database="neo4j") as s:
    out.append(
        [
            dict(rec)
            for rec in s.run(
                "SHOW INDEXES YIELD name, type, labelsOrTypes, properties, state RETURN *"
            )
        ]
    )
    for q, p in [
        (
            "MATCH (n:LBObject {oid:$id}) WHERE n.kind=$kind RETURN n.oid,n.kind,n.ver,n.ts,n.data64",
            dict(id=1, kind=2048),
        ),
        (
            "MATCH (a:LBKey {kid:$s})-[r:LB0]->(b:LBKey) WHERE b.kid IN $ids RETURN a.kid AS src, $t AS k, b.kid AS dst, r.vis AS vis, r.ver AS ver, r.ts AS ts,r.data64 AS data64",
            dict(s=self_key, t=123456789, ids=[self_key]),
        ),
    ]:
        result = s.run("PROFILE " + q, p)
        rows = list(result)
        sumry = result.consume()
        out.append(dict(text=q, params=p, rows=len(rows), plan=sumry.profile))
for label in ["LBObject", "LBKey"]:
    with db.session(database="neo4j") as s:
        out.append(s.run("MATCH (n:" + label + ") RETURN count(n)").single()[0])
db.close()
Path("raw/neo-plan.json").write_text(json.dumps(out, indent=1, default=str))
