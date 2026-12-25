import json
import os
import re
import sys
import time
from pathlib import Path


def name(k):
    p = re.findall(r"[A-Z]+", k)[0]
    return (
        "interactive-"
        + dict(IC="complex", IS="short", INS="update", DEL="delete")[p]
        + "-"
        + re.findall(r"\d+", k)[0]
        + ".cypher"
    )


def text(k):
    q = Path("work/impl/cypher/queries/" + name(k)).read_text()
    return re.sub(r"//[^\n]*|/\*[\s\S]*?\*/", "", q).strip()


types = {
    "IC1": "itiiitttjj tjj",
    "IC2": "ittiti",
    "IC3a": "ittiii",
    "IC3b": "ittiii",
    "IC4": "ti",
    "IC5": "ti",
    "IC6": "ti",
    "IC7": "ittiitib",
    "IC8": "ittiit",
    "IC9": "ittiti",
    "IC10": "ittitt",
    "IC11": "ittti",
    "IC12": "ittji",
    "IC13a": "i",
    "IC13b": "i",
    "IS1": "ttittiti",
    "IS2": "itiiitt",
    "IS3": "itti",
    "IS4": "it",
    "IS5": "itt",
    "IS6": "ititt",
    "IS7": "itiittb",
}


def pgq(k):
    cols = ",".join(
        "v" + str(i) + " " + dict(i="bigint", j="jsonb", b="boolean", t="text")[c]
        for i, c in enumerate(types.get(k, "i").replace(" ", ""))
    )
    return "select * from pgadj.cypher('sfadj',%s,%s::jsonb) AS t(" + cols + ")"


def main():
    engine = sys.argv[1]
    n = int(sys.argv[2])
    spec = sys.argv[3:]
    params = json.load(open("raw/params.json"))
    en = engine == "pg"
    if en:
        import psycopg2

        db = psycopg2.connect("dbname=snb")
        cur = db.cursor()
        cur.execute("LOAD 'pgadj';set statement_timeout='40s'")
        db.commit()
    else:
        from neo4j import GraphDatabase

        db = GraphDatabase.driver(os.environ["BOLT_URL"], auth=None)
        sess = db.session(database="neo4j")
    for k in spec or ["IS" + str(x) for x in range(1, 8)] + [
        k for k in params if k.startswith("INS")
    ] + [k for k in params if k.startswith("DEL") and k != "DEL1"] + ["DEL1"] + [
        k for k in params if k.startswith("IC")
    ]:
        q = text(k)
        for i, p in enumerate(params[k][:n]):
            rec = dict(engine=engine, k=k, i=i)
            start = time.monotonic()
            try:
                if en:
                    cur.execute(pgq(k), (q, json.dumps(p)))
                    rec["rows"] = cur.fetchall()
                else:
                    with sess.begin_transaction(timeout=40) as tx:
                        res = tx.run(q, **p)
                        rec["rows"] = [r.values() for r in res]
                        rec["stats"] = str(res.consume().counters)
                        tx.rollback()
            except Exception as e:
                rec["error"] = str(e)[:800]
            finally:
                if en:
                    db.rollback()
            rec["ms"] = round((time.monotonic() - start) * 1000, 2)
            print(json.dumps(rec, ensure_ascii=False, default=str), flush=True)
            if "error" in rec:
                break
    if not en:
        sess.close()
    db.close()


if __name__ == "__main__":
    main()
