#!/usr/bin/env bash
# Start only newly initialized, local instances and stop them even on failure.
set -euo pipefail
umask 077
here=$(cd "$(dirname "$0")" && pwd)
py=(python3)
if [[ ${MG_PY_NO_SITE:-0} == 1 ]]; then py+=(-S); fi
export OPENBLAS_NUM_THREADS=1
if [[ ${1:-} == --native ]]; then
    cd "${MGBENCH:?Set MGBENCH to the build directory}/native"
    if [[ -x "$PWD/client" ]]; then export PATH="$PWD:$PATH"; fi
    if [[ ${2:-} =~ ^(benchmark|compare_results|validation|graph_bench)$ && ${3:-} == --help ]]; then
        exec "${py[@]}" -c 'import argparse,runpy,sys
def show(parser):
    for option in parser._actions:
        if option.help: option.help=option.help.replace("%","%%")
    parser.print_help()
    sys.exit(0)
argparse.ArgumentParser.parse_args=show
runpy.run_path(sys.argv[1],run_name="__main__")' "$2.py"
    fi
    case "${2:-benchmark}" in
        benchmark|graph_bench|validation|compare_results|zip_benchgraph|python_client)
            exec "${py[@]}" "${2:-benchmark}.py" "${@:3}" ;;
        benchgraph) exec bash -e ./benchgraph.sh "${@:3}" ;;
        *) echo 'Unknown upstream tool' >&2; exit 2 ;;
    esac
fi
if [[ ${1:-} == --prepare-data ]]; then
    exec "${py[@]}" "${MGBENCH:?Set MGBENCH}/data_cache.py" "${@:2}" --fixture upstream
fi
if [[ ${1:-} == --catalog ]]; then
    exec "${py[@]}" "${MGBENCH:?Set MGBENCH}/catalog.py" "${@:2}"
fi
if [[ ${1:-} == --plan-only && ${2:-} == upstream ]]; then
    exec "${py[@]}" "${MGBENCH:?Set MGBENCH}/upstream_suite.py" --plan-only "${@:3}"
fi
if [[ ${1:-} == --help || ${1:-} == -h ]]; then
    echo "Usage: run.sh OUTPUT_DIRECTORY|--plan-only smoke|compare|crud [SCENARIOS...] [OPTIONS]"
    echo "       run.sh OUTPUT_DIRECTORY|--plan-only upstream PATTERN... [OPTIONS]"
    echo "       run.sh --prepare-data PATTERN... [--cache-directory DIR] [--offline]"
    echo "       run.sh --catalog [PATTERN...] | --native TOOL [ARGS...]"
    exec python3 "$here/plan.py" --help
fi
if [[ ${1:-} == --plan-only ]]; then
    exec python3 "$here/plan.py" "${@:2}"
fi
: "${PG_BIN:?PG_BIN is the bin directory of PG18 with pgadj installed}"
: "${NEO_DIST:?NEO_DIST is the unpacked Neo4j distribution}"
: "${MGBENCH:?MGBENCH is the output directory of build.sh}"
MGBENCH=$(cd "$MGBENCH" && pwd)
NEO_DIST=$(cd "$NEO_DIST" && pwd)
PG_BIN=$(cd "$PG_BIN" && pwd)
export PGHOST=127.0.0.1 PGUSER=bench PGDATABASE=lb PGPORT=${PGPORT:-55531} NEO_PORT=${NEO_PORT:-17731}
export PATH="$PG_BIN:$PATH" OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$MGBENCH${PYTHONPATH:+:$PYTHONPATH}"
py=(python3)
if [[ ${MG_PY_NO_SITE:-0} == 1 ]]; then py+=(-S); fi
[[ $# -ge 2 && "$2" =~ ^(smoke|compare|crud|upstream)$ ]] || { echo 'Usage: run.sh new-output-dir smoke|compare|crud|upstream [NR ER ...] [--scale S | --vertices N | --size tiny] [--edges M] [--threads 1,4,16] [--distribution uniform|powerlaw|zipfian|supernode]'; exit 2; }
plan=$("${py[@]}" - "${@:2}" <<'PY'
import os, socket, psycopg2, neo4j
import multiprocessing as mp, sys
from plan import parse
from layout import Layout
if sys.argv[1]=='upstream':
    import json
    from catalog import parse as upstream
    print(json.dumps(upstream(sys.argv[2:]),sort_keys=True))
else:
    plan = parse(sys.argv[1:])
    try:
        Layout(plan)
    except ValueError as exc:
        raise SystemExit(str(exc)) from exc
    print(plan.dump())
root = os.environ["MGBENCH"]
for name in ("UPSTREAM", "benchmark.py", "suite.py", "layout.py", "cases.tsv", "verify.py"):
    if not os.path.isfile(os.path.join(root, name)):
        raise SystemExit(f"Missing {name}. Run build.sh first")
if sys.version_info < (3,10) or mp.get_start_method() != "fork":
    raise SystemExit("Use Python 3.10-3.13 on Linux with fork")
ports = [int(os.environ[n]) for n in ('PGPORT','NEO_PORT')]
if ports[0]==ports[1]: raise ValueError("Use different ports")
for port in ports:
    with socket.socket() as s:
        # A previous local run can leave closed connections in TIME_WAIT.
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        s.bind(('127.0.0.1',port))
        s.listen()
PY
)
connections=$("${py[@]}" -c 'import json,sys; print(json.loads(sys.argv[1])["connections"])' "$plan")
export DB_CPUS=${DB_CPUS:-0-2} CLIENT_CPUS=${CLIENT_CPUS:-3}
db_ncpu=$("${py[@]}" "$MGBENCH/host_config.py")
export PG_SHARED_MB=${PG_SHARED_MB:-768} NEO_PAGECACHE_MB=${NEO_PAGECACHE_MB:-768} NEO_HEAP_MB=${NEO_HEAP_MB:-1750}
for size in "$PG_SHARED_MB" "$NEO_PAGECACHE_MB" "$NEO_HEAP_MB"; do
    [[ "$size" =~ ^[1-9][0-9]{0,8}$ ]] || { echo 'Memory sizes must be positive integer MiB values' >&2; exit 2; }
done
neo_initial=$((NEO_HEAP_MB < 1024 ? NEO_HEAP_MB : 1024))
mkdir -m 700 -- "$1"
export Q=$(cd "$1" && pwd)
cd "$Q"
exec > >(tee run.log) 2>&1
echo "$plan" | tee plan.json
if [[ $2 == upstream ]]; then
    "${py[@]}" -c 'from data_cache import prepare_data
from pathlib import Path
import json
sources=prepare_data(json.loads(Path("plan.json").read_text()))
Path("sources.json").write_text(json.dumps(sources,indent=2)+"\n")
print("Data sources",sources)'
fi
export NEO4J_HOME=$Q/neo NEO4J_CONF=$Q/neo/conf NEO4J_SHUTDOWN_TIMEOUT=20
D=$NEO4J_HOME
cleanup(){
    set +e
    if [[ -f "$D/run/neo4j.pid" ]]; then
        pid=$(cat "$D/run/neo4j.pid")
        if [[ "$pid" =~ ^[1-9][0-9]*$ ]] && grep -aqF "$D" "/proc/$pid/cmdline"; then
            kill -TERM "$pid"
            for _ in {1..60}; do [[ -f "$D/run/neo4j.pid" ]] || break; sleep .25; done
        fi
    fi
    if [[ -f "$Q/pg/postmaster.pid" ]]; then pg_ctl -D "$Q/pg" -m fast -w stop; fi
    date -u
}
trap cleanup EXIT
trap 'exit 130' INT TERM
date -u
echo "DB logical CPUs $DB_CPUS, client logical CPUs $CLIENT_CPUS"
postgres --version
sha256sum "$(pg_config --pkglibdir)/pgadj.so" | tee builds.sha256
mkdir -p "$D"/{plugins,data,run,logs,import}
cp -r "$NEO_DIST/bin" "$NEO_DIST/conf" "$D/"
ln -s "$NEO_DIST/lib" "$D/lib"
grep '^server.jvm.additional=' "$NEO_DIST/conf/neo4j.conf" | grep -v 'ActiveProcessorCount' > "$D/conf/neo4j.conf"
cat >> "$D/conf/neo4j.conf" <<CONF
server.bolt.enabled=true
server.bolt.thread_pool_max_size=$((connections>400 ? connections : 400))
server.http.enabled=false
server.https.enabled=false
server.default_listen_address=127.0.0.1
server.bolt.listen_address=127.0.0.1:$NEO_PORT
server.memory.heap.initial_size=${neo_initial}m
server.memory.heap.max_size=${NEO_HEAP_MB}m
server.memory.pagecache.size=${NEO_PAGECACHE_MB}m
dbms.security.auth_enabled=false
dbms.usage_report.enabled=false
server.jvm.additional=-XX:ActiveProcessorCount=$db_ncpu
CONF
initdb -D "$Q/pg" -U bench -A trust -E UTF8 --locale=C > init.log
cat >>pg/postgresql.conf <<CONF
listen_addresses='127.0.0.1'
port=$PGPORT
max_connections=$connections
superuser_reserved_connections=3
unix_socket_directories=''
shared_buffers='${PG_SHARED_MB}MB'
work_mem='32MB'
jit=off
fsync=on
synchronous_commit=on
full_page_writes=on
max_parallel_workers_per_gather=0
CONF
taskset -c "$DB_CPUS" pg_ctl -D "$Q/pg" -l "$Q/pg.log" -w start
createdb lb
taskset -c "$DB_CPUS" "$D/bin/neo4j" start > neo.log 2>&1 &
neo_start=$!
wait "$neo_start"
suite=suite.py
if [[ $2 == upstream ]]; then suite=upstream_suite.py; fi
taskset -c "$CLIENT_CPUS" "${py[@]}" -u "$MGBENCH/$suite" "${@:2}"
