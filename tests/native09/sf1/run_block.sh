#!/usr/bin/env bash
# Run in an empty isolated working directory with a local Neo4j Community install.
set -euo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
harness=$root/tests/native09/sf1
: "${SF1_DIR:?provide an absolute directory of SF1 csv.zst files}"
: "${NEO4J_HOME:?local Neo4j Community installation}"
[[ $SF1_DIR == /* && $NEO4J_HOME == /* && ! -e tests ]]
if [[ -z ${BLOCK_PINNED:-} ]]; then
  export BLOCK_PINNED=1
  exec taskset -c 0,1 bash "$0"
fi
git -C "$root" archive HEAD tests/k/neo tests/i tests/h/queries tests/l3/queries | tar -x
(cd tests/i && python3 verify_input.py)
cd tests/k
mkdir results
for x in cases.json neo-answers.json;do ln -s "../i/$x" "$x";done
ln -s "$SF1_DIR" neo/input
cmp neo/manifest.json ../i/manifest.json
export PYTHONPATH="$PWD/../i"
python3 - <<'PY'
import socket
with socket.socket() as probe:
    probe.bind(("127.0.0.1",7764))
PY
bash neo/run.sh >results/import.log 2>&1 || { tail -15 results/import.log; tail -15 build/import.log; exit 1; }
cp build/neo/conf/neo4j.conf results/block.conf
bash neo/run.sh start >build/server.log 2>&1 &
console=$!
stop_neo() {
  if kill -0 "$console" 2>/dev/null; then
    bash neo/run.sh stop || tail -10 build/server.log
  fi
  wait "$console" || true
}
trap stop_neo EXIT
(cd neo && python3 -u neo_check.py) |tee results/neo-check.log
python3 -u "$harness/reads.py" block probe |tee results/block-probe.log
python3 -u "$harness/reads.py" block bench |tee results/block-reads.log
python3 -u "$root/tests/l5/bench_write.py" neo 10 sf1 |tee results/block-write.log
stop_neo
trap - EXIT
