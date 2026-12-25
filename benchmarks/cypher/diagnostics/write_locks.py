#!/usr/bin/env python3
"""Execute Cypher against a new, private PG18 cluster. Report locks, not TPS."""

import argparse
import json
import os
import subprocess
import tempfile
import threading
import time
from pathlib import Path

import psycopg2

ROOT = Path(__file__).resolve().parents[1]
node = "MATCH (n:LBObject {oid:$id}) SET n.ver=n.ver+1 RETURN n.ver"
node3 = "MATCH (n:LBObject {oid:$id}) WHERE n.kind=$kind SET n.ver=$ver,n.ts=$ts,n.data64=$x RETURN n.oid"
edge = "MATCH (a:LBKey {kid:$s})-[r:LB0]->(b:LBKey {kid:$b}) "
edge4 = "SET r.ts=$ts,r.vis=$vis,r.ver=$ver,r.data64=$x RETURN r.vis"
merge = "MATCH (a:LBKey {kid:$s}) MERGE (b:LBKey {kid:$b}) MERGE (a)-[r:LB0]->(b) "
cases = {
    "read": "MATCH (n:LBObject {oid:$id}) RETURN n.ver",
    "node_set": node,
    "node_set3": node3,
    "edge_ts": edge + "SET r.ts=$ts RETURN r.ts",
    "edge_json": edge + "SET r.vis=$vis RETURN r.vis",
    "edge_set4": edge + edge4,
    "edge_hide": edge + "SET r.vis=0 RETURN r.vis",
    "add_node": "MATCH (s:LBCounter {sid:1}) SET s.lastId=s.lastId+1 WITH s.lastId AS nextId CREATE (n:LBObject {oid:nextId,kind:$kind,ver:$ver,ts:$ts,data64:$x}) RETURN n.oid",
    "merge4": merge + edge4,
    "edge_delete": edge + "WITH r,r.ts AS old DELETE r RETURN old",
    "node_delete": "MATCH (n:LBObject {oid:$id}) WITH n,n.oid AS old DELETE n RETURN old",
    "create": "CREATE (n:LBKey {kid:$new}) RETURN n.kid",
    "batch": "UNWIND $ids AS k MATCH (n:LBObject {oid:k}) SET n.ver=$ver RETURN n.oid",
}


def query(c, name, key=1, plan=False):
    params = dict(
        id=key,
        kind=2048,
        ts=900,
        vis=2,
        ver=7,
        x="Yg==",
        s=key,
        b=key + 1,
        new=90000 + key,
        ids=list(range(1, key + 1)),
    )
    if name == "edge_sibling":
        name = "edge_ts"
        params.update(s=1, b=3)
    if name == "merge_missing":
        name = "merge4"
        params.update(b=90000 + key)
    prefix = "EXPLAIN (ANALYZE, WAL, FORMAT JSON) " if plan else ""
    c.execute(
        prefix + "SELECT * FROM pgadj.cypher('lb',%s,%s::jsonb) AS t(v bigint)",
        (cases[name], json.dumps(params)),
    )
    rows = c.fetchall()
    if not rows:
        raise ValueError("missing fixture row: " + name)
    return rows


def locks(c, pid):
    c.execute(
        """SELECT locktype,mode,granted,CASE WHEN locktype='advisory' AND objsubid=2 AND classid=1415009 THEN 'graph'
 WHEN locktype='advisory' AND objsubid=1 THEN 'owner' ELSE locktype END family,
 relation::regclass::text, page FROM pg_locks WHERE pid=%s AND (locktype='advisory' OR NOT granted) ORDER BY 1,2,3,4""",
        (pid,),
    )
    return [
        dict(kind=k, mode=m, granted=g, family=f, relation=r, page=p)
        for k, m, g, f, r, p in c.fetchall()
    ]


def evidence(c, observer, name, key=1):
    rows = query(c, name, key, True)
    plan = rows[0][0][0]["Plan"]
    c.execute(
        "SELECT relname,n_tup_ins,n_tup_upd,n_tup_del,n_tup_hot_upd FROM pg_stat_xact_user_tables WHERE relname in ('objects','links','write_ids') ORDER BY relname"
    )
    changes = {r[0]: r[1:] for r in c.fetchall()}
    held = locks(observer, c.connection.get_backend_pid())
    c.connection.rollback()
    return dict(name=name, key=key, held=held, changes=changes, plan=plan)


def waiter(observer, c, name, key):
    pid = c.connection.get_backend_pid()
    result = {}

    def issue():
        try:
            result["value"] = query(c, name, key)[0][0]
        except Exception as e:
            result["error"] = str(e)

    t = threading.Thread(target=issue)
    t.start()
    end = time.monotonic() + 8
    while t.is_alive():
        waits = [r for r in locks(observer, pid) if not r["granted"]]
        if waits:
            observer.execute("SELECT pg_blocking_pids(%s)", (pid,))
            result.update(waits=waits, blockers=observer.fetchone()[0])
            break
        if time.monotonic() > end:
            raise TimeoutError(name)
        time.sleep(0.01)
    return t, result


def experiment(sockets):
    conns = [
        psycopg2.connect(host=sockets, port=57481, user="bench", dbname="postgres")
        for _ in range(4)
    ]
    a, b, c, observer = [db.cursor() for db in conns]
    for db in conns:
        db.autocommit = True
        cur = db.cursor()
        cur.execute("LOAD 'pgadj';SET statement_timeout='20s';SET lock_timeout='15s'")
        db.autocommit = db == observer.connection
    out = dict(stats=[], pairs=[])
    for name in [
        "node_set",
        "node_set3",
        "edge_ts",
        "edge_json",
        "edge_set4",
        "merge4",
        "merge_missing",
        "create",
        "add_node",
        "edge_hide",
        "edge_delete",
        "node_delete",
        "batch",
        "batch",
    ]:
        key = (
            1
            if name != "batch"
            else 512
            if out["stats"][-1]["name"] != "batch"
            else 513
        )
        # Stats for rolled-back subtransactions can remain visible on a reused
        # backend. Use a fresh backend for each per-statement write count.
        single = psycopg2.connect(
            host=sockets, port=57481, user="bench", dbname="postgres"
        )
        try:
            cur = single.cursor()
            cur.execute("LOAD 'pgadj'; SET statement_timeout='20s'")
            single.commit()
            entry = evidence(cur, observer, name, key)
        finally:
            single.close()
        out["stats"].append(entry)
        print(
            name,
            key,
            entry["changes"],
            {
                k: entry["plan"].get(k)
                for k in [
                    "Heap write batches",
                    "Locked write targets",
                    "Maintenance arcs examined",
                ]
            },
            flush=True,
        )
    tests = [
        ("node_set", "node_set", 8),
        ("node_set", "node_set", 1),
        ("node_set", "edge_ts", 8),
        ("edge_ts", "edge_ts", 8),
        ("edge_ts", "edge_sibling", 1),
        ("edge_ts", "edge_ts", 1),
        ("merge4", "node_set", 8),
        ("node_set", "merge4", 8),
        ("merge4", "merge4", 8),
        ("merge_missing", "edge_ts", 8),
        ("edge_delete", "edge_ts", 8),
        ("node_delete", "node_set", 8),
        ("create", "node_set", 8),
        ("merge4", "read", 8),
        ("edge_hide", "edge_hide", 8),
    ]
    for held, requested, key in tests:
        query(a, held)
        thread, seen = waiter(observer, b, requested, key)
        a.connection.rollback()
        thread.join()
        b.connection.rollback()
        if "error" in seen:
            raise RuntimeError(seen)
        out["pairs"].append(dict(holder=held, request=requested, key=key, **seen))
        print(held, requested, key, seen, flush=True)
    # An earlier graph X waiter can delay a later compatible S request.
    query(a, "node_set")
    t2, second = waiter(observer, b, "merge4", 8)
    t3, third = waiter(observer, c, "node_set", 16)
    out["queue"] = dict(
        pids=[db.get_backend_pid() for db in conns], second=second, third=third
    )
    a.connection.rollback()
    t2.join()
    b.connection.rollback()
    t3.join()
    c.connection.rollback()
    # Commit a real increment, then check the follower uses the current value.
    before = query(a, "node_set")[0][0]
    t4, last = waiter(observer, b, "node_set", 1)
    a.connection.commit()
    t4.join()
    b.connection.commit()
    after = query(a, "read")[0][0]
    out["increment"] = dict(first=before, second=last, final=after)
    if after != before + 1 or last.get("value") != after:
        raise ValueError(out["increment"])
    for db in conns:
        db.close()
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True)
    args = p.parse_args()
    if os.geteuid() == 0:
        raise SystemExit("Run as a regular user")
    if args.out.exists():
        raise FileExistsError(args.out)
    with tempfile.TemporaryDirectory(prefix="pgadj-lock-") as tmp:
        root = Path(tmp)
        work = root / "work"
        work.mkdir()
        cluster = root / "db"
        env = {k: v for k, v in os.environ.items() if not k.startswith("PG")}
        env.update(PGHOST=tmp, PGPORT="57481", PGUSER="bench", PGDATABASE="postgres")

        def run(*cmd):
            subprocess.run(
                cmd, cwd=root, env=env, check=True, stdout=subprocess.DEVNULL
            )

        (work / "nodes.tsv").write_text(
            "".join(f"{i}\t2048\t1\t100\tYQ==\n" for i in range(1, 1025))
        )
        (work / "edges.tsv").write_text(
            "".join(
                f"{x}\t123456789\t{y}\t1\t1\t100\tYQ==\n"
                for x, y in [(1, 3)] + [(i, i + 1) for i in range(1, 1024)]
            )
        )
        run(
            "initdb",
            "-U",
            "bench",
            "-D",
            cluster,
            "-A",
            "trust",
            "-E",
            "UTF8",
            "--locale=C",
        )
        with (cluster / "postgresql.conf").open("a") as f:
            f.write(
                f"\nlisten_addresses=''\nunix_socket_directories='{tmp}'\nport=57481\nshared_buffers='64MB'\njit=off\n"
            )
        run("pg_ctl", "-D", cluster, "-l", root / "pg.log", "-w", "start")
        try:
            run(
                "psql",
                "-X",
                "-v",
                "ON_ERROR_STOP=1",
                "-v",
                "nodes=1024",
                "-f",
                ROOT / "sql/lb.sql",
            )
            result = experiment(tmp)
            with args.out.open("x") as f:
                json.dump(result, f, indent=2)
        except Exception:
            print((root / "pg.log").read_text()[-1200:])
            raise
        finally:
            run("pg_ctl", "-D", cluster, "-m", "fast", "-w", "stop")


if __name__ == "__main__":
    main()
