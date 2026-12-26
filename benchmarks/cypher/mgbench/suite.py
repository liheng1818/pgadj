"""Run paired mgbench command lines and retain unmodified JSON for every window."""
import contextlib
import json
import os
from pathlib import Path
import runpy
import shlex
import platform
import psycopg2
import neo4j
import sys

from fixture import prepare
from plan import windows, path_for, entry, selection


def measure(row, vendor):
    build = Path(os.environ["MGBENCH"])
    port = os.environ["PGPORT" if vendor == 'pgadj' else "NEO_PORT"]
    op = row["op"]
    n = row["count"]+row["warm"]
    extra = []
    if op == "demo":
        pattern = 'demo/default/test/get_node_by_id'
    elif op == "mix":
        pattern = "graphcrud/default/traffic/*"
        extra = ["--workload-realistic",str(n),"10","80","10","0"]
    else:
        pattern = f"graphcrud/default/crud/{op}"
    dest = path_for(row,vendor)
    argv = [str(build/"benchmark.py"),pattern,"--vendor-name",vendor,"--client-language","python",
            "--installation-type","external","--no-authorization","--customer-workloads",str(build/"graph_crud.py"),
            "--num-workers-for-benchmark",str(row['workers']),"--export-results",str(dest),
            "--no-load-query-counts","--no-save-query-counts","--cache-directory",".cache",*extra,
            "--vendor-specific","preloaded=1",f"port={port}",f"slot={row['slot']}",f"count={n}",f"warm={row['warm']}"]
    saved = sys.argv
    try:
        sys.argv = argv
        with open("driver.log","a") as log, contextlib.redirect_stdout(log):
            print(shlex.join(argv),flush=True)
            runpy.run_path(argv[0],run_name="__main__")
    finally:
        sys.argv = saved
    stat = entry(json.loads(dest.read_text()), row)
    if stat["count"] != row["count"] or stat["num_workers"] != row["workers"]:
        raise ValueError(dest)
    print(dest.stem, f"{stat['throughput']:.1f} ops/s p99={1000*stat['latency_stats']['p99']:.3f} ms retries={stat['retries']}",flush=True)
    return stat['input_sha256']


def run(mode, names):
    Path('raw').mkdir()
    Path("mode").write_text(mode)
    Path("scenarios").write_text(" ".join(names)+"\n")
    metadata = dict(mgbench=Path(os.environ["MGBENCH"],"UPSTREAM").read_text().strip(),
                    python=platform.python_version(), driver_neo4j=neo4j.__version__,
                    driver_psycopg2=psycopg2.__version__, db_cpus=[0,1,2],
                    client_cpus=sorted(os.sched_getaffinity(0)))
    Path("environment.json").write_text(json.dumps(metadata,indent=2)+"\n")
    for row in windows(mode, names):
        hashes = [measure(row,v) for v in row["order"]]
        if hashes[0] != hashes[1]:
            raise ValueError(f"Different inputs for {row}")
    print("Paired inputs PASS")


if __name__ == "__main__":
    names = selection(sys.argv[2:])
    prepare()
    run(sys.argv[1], names)
    from verify import verify
    verify()
    from report import report
    report()
