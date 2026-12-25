import os

"""Outside timing, reconstruct distinct write keys from upstream parquet and check final effects."""
import collections
import csv
import json

import duckdb
import psycopg2
from neo4j import GraphDatabase


def log(e):
    return collections.Counter(
        (op, int(orig))
        for op, s, t, d, r, orig in list(
            csv.reader(
                open("raw/snb-" + e + "/LDBC-SNB-results_log.csv"), delimiter="|"
            )
        )[1:]
        if op.startswith(("LdbcInsert", "LdbcDelete"))
    )


def jobs():
    a, b = log("pg"), log("neo")
    if a != b:
        raise ValueError("streams differ")
    if not a:
        raise ValueError(
            "No updates were run. Check update streams, driver.log and operation_count."
        )
    db = duckdb.connect()
    db.execute("set threads=1")
    result = []
    for op in sorted(set(k[0] for k in a)):
        ins = op.startswith("LdbcInsert")
        i = int(op[10])
        sub = "inserts" if ins else "deletes"
        name = "Person Person_likes_Post Person_likes_Comment Forum Forum_hasMember_Person Post Comment Person_knows_Person".split()[
            i - 1
        ]
        first = "creationDate" if ins else "deletionDate"
        keys = {ts: v for (o, ts), v in a.items() if op == o}
        ds = db.execute(
            f"select * from 'work/streams/{sub}/{name}.parquet' where {first} in ({','.join(map(str, keys))})"
        )
        cols = [k[0] for k in ds.description]
        rows = [dict(zip(cols, z)) for z in ds.fetchall()]
        freq = collections.Counter(x[first] for x in rows)
        if freq != keys:
            print(
                "Tied timestamps, excluding ambiguous entries:",
                op,
                [(k, keys[k], freq[k]) for k in keys if freq[k] != keys[k]],
            )
        for d in rows:
            ts = d[first]
            if keys[ts] != freq[ts]:
                continue
            if i in (1, 4, 6, 7):
                p = dict(a=d["id"])
                pattern = f"(a:{name} {{id:$a}})"
                target = "a"
            else:
                x, rel, y = name.split("_")
                r = {2: "LIKES", 3: "LIKES", 5: "HAS_MEMBER", 8: "KNOWS"}[i]
                p = dict(
                    a=d["Person1Id" if i == 8 else x + "Id"],
                    b=d["Person2Id" if i == 8 else y + "Id"],
                )
                pattern = "(a:" + x + " {id:$a})-[r:" + r + "]->(b:" + y + " {id:$b})"
                target = "r"
            ret = target + ".creationDate" if ins else "count(" + target + ")"
            result.append(
                (op, ts, "MATCH " + pattern + " RETURN " + ret, p, [ts] if ins else [0])
            )
    db.close()
    return result


def execute(e, jobs):
    out = []
    if e == "pg":
        db = psycopg2.connect("dbname=snb")
        cur = db.cursor()
        cur.execute("LOAD 'pgadj';set statement_timeout='30s'")
    else:
        db = GraphDatabase.driver(os.environ["BOLT_URL"], auth=None)
        sess = db.session()
    for op, ts, q, p, expect in jobs:
        if e == "pg":
            cur.execute(
                "select * from pgadj.cypher('sfadj',%s,%s::jsonb) AS t(v bigint)",
                (q, json.dumps(p)),
            )
            out.append([r[0] for r in cur.fetchall()])
        else:
            out.append([r[0] for r in sess.run(q, p)])
    if e == "pg":
        db.rollback()
    else:
        sess.close()
    db.close()
    return out


if __name__ == "__main__":
    j = jobs()
    if not j:
        raise ValueError("No unambiguous write targets")
    print("checkable", len(j), flush=True)
    a = execute("pg", j)
    b = execute("neo", j)
    with open("raw/effects.csv", "w") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "op",
                "ts",
                "parameters",
                "expected",
                "pg",
                "neo",
                "match",
                "both_expected",
            ]
        )
        for (op, t, q, p, expect), x, y in zip(j, a, b):
            w.writerow(
                [op, t, json.dumps(p), expect, x, y, int(x == y), int(x == y == expect)]
            )
    print(
        "same",
        sum(x == y for x, y in zip(a, b)),
        "both expected",
        sum(x == y == o[-1] for o, x, y in zip(j, a, b)),
    )
