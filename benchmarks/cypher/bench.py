#!/usr/bin/env python3
"""Isolated Cypher comparison. Use build.py once before prepare or run."""

import argparse
import datetime
import json
import os
import re
import shutil
import socket
import subprocess
import sys
from pathlib import Path

from build import ROOT, SOURCES, classpath
from download_v2 import manifest

SINGLES = "getnode getlink getlinklist countlink updatenode updatelink addlink deletelink addnode deletenode".split()


def options():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("command", choices=["plan", "prepare", "run", "report"])
    p.add_argument("--suite", choices=["linkbench", "ldbc", "both"], default="both")
    p.add_argument("--sf", type=int, choices=[1, 10, 100], default=1)
    p.add_argument("--nodes", type=int, default=100000)
    p.add_argument("--concurrency", default="1,4,16")
    p.add_argument(
        "--singles", action="store_true", help="Also run the ten one-worker diagnostics"
    )
    p.add_argument(
        "--diagnose",
        action="store_true",
        help="Run separate fixed-key and protocol controls",
    )
    p.add_argument(
        "--smoke",
        action="store_true",
        help="Non-scoring short LinkBench check. Use --operations for SNB.",
    )
    p.add_argument("--threads", type=int, default=4)
    p.add_argument("--operations", type=int, default=1800)
    p.add_argument("--tcr", type=float, default=0.28)
    p.add_argument("--batch-days", type=int)
    p.add_argument("--home", type=Path, default=Path("bench-work"))
    p.add_argument("--data", type=Path, help="Extracted v2 inputs. Default: HOME/data")
    p.add_argument(
        "--csv-inputs",
        action="store_true",
        help="Exploratory run only: project CSV batches instead of using raw Parquet",
    )
    p.add_argument(
        "--offline",
        action="store_true",
        help="Require previously extracted input files",
    )
    p.add_argument(
        "--run-id",
        default=datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ"),
    )
    p.add_argument("--pg-port", type=int, default=55432)
    p.add_argument("--bolt-port", type=int, default=17687)
    p.add_argument(
        "--cpus",
        help="Allowed CPU IDs in order, last one runs the client. Default: first four.",
    )
    p.add_argument("--first", choices=["pg", "neo"], default="pg")
    a = p.parse_args()
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9._-]*", a.run_id):
        p.error("invalid run-id")
    a.home = a.home.resolve()
    a.data = (a.data or a.home / "data").resolve()
    if any(
        re.search(r"[^a-zA-Z0-9_./+-]", str(path)) for path in (a.home, a.data, ROOT)
    ):
        p.error("Use paths without spaces, quotes or special characters")
    if not re.fullmatch(r"[1-9]\d*(,[1-9]\d*)*", a.concurrency):
        p.error("invalid concurrency")
    a.concurrency = list(map(int, a.concurrency.split(",")))
    if len(set(a.concurrency)) != len(a.concurrency):
        p.error("duplicate concurrency")
    if a.nodes < 1000 or min(a.operations, a.threads) < 1 or not 0 < a.tcr < 1e8:
        p.error("invalid scale or timing")
    if a.batch_days is None:
        a.batch_days = 34 if a.sf == 1 else 1
    if a.batch_days <= 0:
        p.error("batch-days must be positive")
    allowed = sorted(os.sched_getaffinity(0))
    ids = list(map(int, a.cpus.split(","))) if a.cpus else allowed[:4]
    if len(ids) < 2 or len(set(ids)) != len(ids) or set(ids) - set(allowed):
        p.error("at least two distinct allowed CPUs required")
    a.cpus = ids
    return a


def describe(a, suite):
    plan = dict(
        suite=suite,
        db_cpus=a.cpus[:-1],
        client_cpu=a.cpus[-1],
        sources=SOURCES,
        first=a.first,
    )
    if suite == "linkbench":
        plan.update(
            nodes=a.nodes,
            concurrency=a.concurrency,
            singles=SINGLES if a.singles else [],
            smoke=a.smoke,
            diagnose=a.diagnose,
        )
    else:
        plan.update(
            csv_projection=a.csv_inputs,
            version=2,
            sf=a.sf,
            release=f"https://github.com/liheng1818/pgadj/releases/tag/ldbc-snb-v2-sf{a.sf}",
            files=[f["name"] for f in manifest(a.sf)["files"]],
            threads=a.threads,
            operations=a.operations,
            tcr=a.tcr,
            batch_days=a.batch_days,
            disabled=["IC14a", "IC14b"],
            raw_in_release=a.sf != 100,
        )
    return plan


def inputs(a):
    data = a.data
    sf = a.sf
    snb = (
        data
        / f"bi-sf{sf}-composite-merged-fk/graphs/csv/bi/composite-merged-fk/initial_snapshot"
    )
    parquet = data / f"bi-sf{sf}-raw/graphs/parquet/raw"
    factors = data / f"factors-sf{sf}/parquet/raw/composite-merged-fk"
    ready = data / f"prepared-sf{sf}"
    if not a.csv_inputs and sf == 100 and not parquet.is_dir() and not ready.is_dir():
        raise SystemExit(
            "SF100 release contains CSV + factors only. Supply prepared-sf100 or generate matched inputs with generate_v2.sh 100 "
            + str(data)
        )
    need_setup = (
        not factors.is_dir()
        if a.csv_inputs
        else not (ready.is_dir() or (parquet.is_dir() and factors.is_dir()))
    )
    if not a.offline and (not snb.is_dir() or need_setup):
        subprocess.run(
            [
                sys.executable,
                ROOT / "download_v2.py",
                "--sf",
                str(sf),
                "--data",
                data,
                "--extract",
            ],
            check=True,
        )
    if not (snb / "dynamic/Person").is_dir():
        raise ValueError(f"Missing v2 snapshot: {snb}")
    if a.csv_inputs:
        print(
            "Exploratory CSV-derived inputs: pre-snapshot deletion history is incomplete."
        )
        paths = {"snapshot": snb, "factors": factors}
    elif ready.is_dir():
        paths = {
            "snapshot": snb,
            "parameters": ready / "parameters",
            "streams": ready / "streams",
        }
    else:
        paths = {"snapshot": snb, "parquet": parquet, "factors": factors}
    for path in paths.values():
        if not path.is_dir():
            raise ValueError(f"Missing {path}")
    return paths


def report(case, suite):
    def tool(name, *args):
        subprocess.run(
            [sys.executable, ROOT / "tools" / name, *args], cwd=case, check=True
        )

    if suite == "linkbench":
        tool("analyze_lb.py")
    else:
        tool("analyze_snb.py", "raw/snb-pg", "raw/snb-neo")
        tool("snbcmp.py")


def execute(a, suite, links):
    plan = describe(a, suite)
    case = (
        a.home
        / "runs"
        / a.run_id
        / (f"linkbench-n{a.nodes}" if suite == "linkbench" else f"ldbc-sf{a.sf}")
    )
    if a.command == "plan":
        print(json.dumps({"case": str(case), **plan}, indent=2))
        return
    if a.command == "report":
        report(case, suite)
        return
    home = a.home
    neo = Path((home / "neo.path").read_text())
    if not (home / "bin/Bench.class").exists():
        raise SystemExit("Run build.py first")
    info = case / "settings.json"
    if case.exists():
        if (
            a.command != "run"
            or not (case / "prepared").is_file()
            or (case / "started").exists()
        ):
            raise FileExistsError(f"{case}: use a new --run-id")
        if json.loads(info.read_text()) != json.loads(json.dumps(plan)):
            raise ValueError("Repeat the same options used for prepare")
    else:
        case.mkdir(parents=True)
        info.write_text(json.dumps(plan, indent=2))
        for name in ["work", "work/source", "raw"]:
            (case / name).mkdir()
        (case / "work/impl").symlink_to(home / "src/impl")
        for name, path in links.items():
            (case / "work/source" / name).symlink_to(path)

    def main(stage):
        print(f"{stage} {case}", flush=True)
        env = os.environ.copy()
        for key in (
            "PGSERVICE",
            "PGSERVICEFILE",
            "PGOPTIONS",
            "PGPASSWORD",
            "NEO4J_HOME",
            "NEO4J_CONF",
            "PGHOSTADDR",
        ):
            env.pop(key, None)
        env.update(
            {
                k: str(v)
                for k, v in dict(
                    ROOT=ROOT,
                    CACHE=home,
                    NEO_DIST=neo,
                    CP=classpath(home, neo),
                    LINKBENCH_HOME=home / "src/linkbench",
                    EDGE_BIN=home / "bin/edge",
                    PGUSER="bench",
                    PGHOST="127.0.0.1",
                    PGDATABASE="postgres",
                    PGPORT=a.pg_port,
                    BOLT_PORT=a.bolt_port,
                    BOLT_URL=f"bolt://127.0.0.1:{a.bolt_port}",
                    SUITE=suite,
                    SF=a.sf,
                    LB_NODES=a.nodes,
                    CONCURRENCY=" ".join(map(str, a.concurrency)),
                    DO_SINGLES=int(a.singles),
                    SINGLES=" ".join(SINGLES),
                    DIAGNOSE=int(a.diagnose),
                    TCR=a.tcr,
                    OPERATIONS=a.operations,
                    THREADS=a.threads,
                    BATCH_DAYS=a.batch_days,
                    CSV_INPUTS=int(a.csv_inputs),
                    SMOKE=int(a.smoke),
                    FIRST=a.first,
                    DB_CPUS=",".join(map(str, a.cpus[:-1])),
                    CLIENT_CPU=a.cpus[-1],
                    DB_CORES=len(a.cpus) - 1,
                    PYTHON=sys.executable,
                    TZ="UTC",
                ).items()
            }
        )
        subprocess.run(
            ["bash", ROOT / "stage.sh", stage], cwd=case, env=env, check=True
        )

    if not (case / "prepared").exists():
        main("prepare")
        (case / "prepared").touch()
    if a.command == "run":
        if a.pg_port == a.bolt_port:
            raise ValueError("ports must differ")
        for port in [a.pg_port, a.bolt_port]:
            with socket.socket() as sock:
                sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                sock.bind(("127.0.0.1", port))
        (case / "started").touch(exist_ok=False)
        main("run")
        report(case, suite)
        (case / "finished").touch()


def main():
    a = options()
    suites = ["linkbench", "ldbc"] if a.suite == "both" else [a.suite]
    if a.command == "run":
        if os.geteuid() == 0:
            raise SystemExit("Run with a non-root account")
        for app in ["pg_ctl", "initdb", "psql", "createdb", "taskset", "java"]:
            if not shutil.which(app):
                raise SystemExit(f"Missing {app}")
    data = inputs(a) if "ldbc" in suites and a.command in ("run", "prepare") else {}
    for suite in suites:
        execute(a, suite, data if suite == "ldbc" else {})


if __name__ == "__main__":
    main()
