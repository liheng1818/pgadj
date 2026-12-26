#!/usr/bin/env bash
# Build the Python client and benchmark CLI from the pinned mgbench sources.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
py=(python3)
if [[ ${MG_PY_NO_SITE:-0} == 1 ]]; then py+=(-S); fi
src=$(cd "$(dirname "$0")" && pwd)
[[ $# == 2 ]] || { echo 'Usage: build.sh PATH_TO_tests/mgbench NEW_BUILD_DIR'; exit 2; }
up=$(cd "$1" && pwd)
(cd "$up" && sha256sum -c --quiet "$src/mgbench.sha256")
mkdir -- "$2"
dest=$(cd "$2" && pwd)
cd "$dest"
while read -r sha name; do
    mkdir -p "$(dirname "$name")"
    cp "$up/$name" "$name"
done < "$src/mgbench.sha256"
patch --batch --fuzz=0 -p1 < "$src/mgbench.patch"
cp "$src"/{paired.py,graph_crud.py,fixture.py,plan.py,suite.py,report.py,verify.py,dashboard.py,test_suite.py,UPSTREAM} "$src/../crud/cases.tsv" .
cp "$src/../crud/setup.sql" .
"${py[@]}" -m compileall -q .
"${py[@]}" - <<'PY'
import helpers, benchmark, paired, graph_crud, python_client
from constants import GraphVendors
assert 'pgadj' in GraphVendors.get_all_vendors()
registry=helpers.get_available_workloads("graph_crud.py")
assert 'demo' in registry and len(registry['graphcrud'][1]['crud']) == 13
print('mgbench Python client and workload registry ready')
PY
export MGBENCH="$dest"
"${py[@]}" test_suite.py
