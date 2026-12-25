"""Load the LinkBench fixture or index the imported CSV graph."""

import json
import os
import time
from pathlib import Path

from neo4j import GraphDatabase


def query(q):
    print(time.ctime(), q[:90], flush=True)
    with driver.session(database="neo4j") as session:
        result = session.run(q)
        rows = list(result)
        print(rows[:1], result.consume().counters, flush=True)
        return rows[0][0] if rows else None


def load(file, command):
    query(f"""LOAD CSV FROM 'file:///{file}.tsv' AS x FIELDTERMINATOR '\\t'
CALL (x) {{ {command} }} IN TRANSACTIONS OF 5000 ROWS""")


def linkbench():
    nodes = int(os.environ["LB_NODES"])
    for label, key in [("LBObject", "oid"), ("LBKey", "kid"), ("LBCounter", "sid")]:
        query(f"CREATE CONSTRAINT FOR (a:{label}) REQUIRE a.{key} IS UNIQUE")
    query("CREATE (:LBCounter {sid:1,lastId:" + str(nodes) + "})")
    load(
        "nodes",
        'CREATE (:LBObject {oid:toInteger(x[0]),kind:toInteger(x[1]),ver:toInteger(x[2]),ts:toInteger(x[3]),data64:coalesce(x[4],"")})',
    )
    load("keys", "CREATE (:LBKey {kid:toInteger(x[0])})")
    for i in [0, 1]:
        load(
            "edge" + str(i),
            f'MATCH (a:LBKey {{kid:toInteger(x[0])}}),(b:LBKey {{kid:toInteger(x[2])}}) CREATE (a)-[:LB{i} {{vis:toInteger(x[3]),ver:toInteger(x[4]),ts:toInteger(x[5]),data64:coalesce(x[6],"")}}]->(b)',
        )
    if query("MATCH (n:LBObject) RETURN count(n)") != nodes:
        raise ValueError("node count")
    return sum(1 for _ in open("work/edges.tsv", "rb"))


def snb():
    for label in "Person Message Post Comment Forum City Country University Company Tag TagClass".split():
        query(f"CREATE CONSTRAINT FOR (n:{label}) REQUIRE n.id IS UNIQUE")
    query("CREATE INDEX FOR (n:Person) ON (n.firstName)")
    counts = json.loads(Path("work/sf/counts.json").read_text())
    if query("MATCH (n) RETURN count(n)") != counts["vertices"]:
        raise ValueError("snapshot size")
    return counts["edges"]


with GraphDatabase.driver(
    os.environ["BOLT_URL"], auth=None, connection_timeout=5
) as driver:
    for t in range(240):
        try:
            driver.verify_connectivity()
            break
        except Exception:
            time.sleep(2)
    else:
        raise TimeoutError("Neo4j did not become ready")
    expected = linkbench() if os.environ["SUITE"] == "linkbench" else snb()
    query("CALL db.awaitIndexes(7200)")
    if query("MATCH ()-[r]->() RETURN count(r)") != expected:
        raise ValueError("relationship count")
