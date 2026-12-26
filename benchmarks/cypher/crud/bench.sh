#!/usr/bin/env bash
# Run the 12 single-operation comparisons in a fresh private working directory.
set -euo pipefail
code=$(cd "$(dirname "$0")" && pwd)
: "${PG_OLD_BIN:?Set the original PostgreSQL bin directory}"
: "${PG_NEW_BIN:?Set the optimized PostgreSQL bin directory}"
: "${NEO_DIST:?Set NEO_DIST to the unpacked Neo4j distribution}"
: "${LB:?Set LB to the benchmark directory containing lib/}"
export LB NEO_DIST PG_OLD_BIN PG_NEW_BIN
export WARM_MS=${WARM_MS:-1000} SAMPLE_MS=${SAMPLE_MS:-3500}
export ONLY_PROBE=false SKIP_PROBE=false OUTPUT=results.csv
for n in "$WARM_MS" "$SAMPLE_MS" "${LIMIT_S:-590}"; do
    [[ $n =~ ^[1-9][0-9]*$ ]] || { echo "durations must be positive whole numbers"; exit 2; }
done
export LOAD_CASE=${2:-crud}
if [[ $# -lt 1 || $# -gt 2 || ! $LOAD_CASE =~ ^(crud|disjoint|hot)$ ]]; then
    echo "Usage: bash bench.sh NEW_OUTPUT_DIRECTORY [crud|disjoint|hot]"; exit 2
fi
[[ "$PG_OLD_BIN" != "$PG_NEW_BIN" ]] || { echo "PG builds must be distinct";exit 2; }
python3 - <<'PY'
import os, socket, neo4j, psycopg2
if not set(range(4)) <= os.sched_getaffinity(0):
    raise SystemExit("CPUs 0-3 required for the configured pinning")
for port in (55510,55511,17706):
    with socket.socket() as s:
        s.bind(("127.0.0.1",port))
PY
mkdir -m 700 -- "$1"
export Q=$(cd "$1" && pwd)
cp "$code"/{Db.java,Crud.java,Verify.java,setup.sql,cases.tsv,client.sh,adjacency.py,verify.sh,report.py,run.sh} "$Q/"
if [[ $LOAD_CASE != crud ]];then
    cp "$code"/writes/{Quick.java,setup.sql} "$Q/"
fi
cd "$Q"
sha256sum "$("$PG_OLD_BIN/pg_config" --pkglibdir)/pgadj.so" "$("$PG_NEW_BIN/pg_config" --pkglibdir)/pgadj.so" > builds.sha256
printf 'Warmup %s ms, sample %s ms. Logging in %s\n' "$WARM_MS" "$SAMPLE_MS" "$Q"
timeout --kill-after=8 "${LIMIT_S:-590}" bash run.sh 2>&1 | tee run.log
