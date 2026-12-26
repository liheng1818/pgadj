#!/usr/bin/env bash
# Build the Python client and benchmark CLI from the pinned mgbench sources.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
py=(python3)
if [[ ${MG_PY_NO_SITE:-0} == 1 ]]; then py+=(-S); fi
src=$(cd "$(dirname "$0")" && pwd)
[[ $# == 2 ]] || { echo 'Usage: build.sh PATH_TO_tests/mgbench|--fetch NEW_BUILD_DIR'; exit 2; }
if [[ $1 == --fetch ]]; then
    # Keep tests/e2e available to the native HA runner, alongside its licenses.
    checkout="$2.memgraph"
    mkdir -- "$checkout"
    git -C "$checkout" init -q
    git -C "$checkout" remote add origin https://github.com/memgraph/memgraph.git
    git -C "$checkout" sparse-checkout set tests/mgbench tests/e2e licenses
    git -C "$checkout" fetch --depth=1 --filter=blob:none origin "$(cat "$src/UPSTREAM")"
    git -C "$checkout" checkout --detach FETCH_HEAD
    up=$(cd "$checkout/tests/mgbench" && pwd)
else
    up=$(cd "$1" && pwd)
fi
if [[ -n ${MG_NATIVE_BUILD:-} ]]; then
    MG_NATIVE_BUILD=$(cd "$MG_NATIVE_BUILD" && pwd)
fi
(cd "$up" && sha256sum -c --quiet "$src/mgbench.sha256" "$src/native.sha256")
mkdir -- "$2"
dest=$(cd "$2" && pwd)
cd "$dest"
while read -r sha name; do
    mkdir -p "$(dirname "$name")"
    cp "$up/$name" "$name"
done < "$src/mgbench.sha256"
# Isolate the unmodified CLI, clients, runners and original workloads.
mkdir native
while read -r sha name; do
    mkdir -p "native/$(dirname "$name")"
    cp "$up/$name" "native/$name"
done < <(cat "$src/mgbench.sha256" "$src/native.sha256")
chmod +x native/benchgraph.sh
if [[ -f "$up/../e2e/interactive_mg_runner.py" ]]; then
    ln -s "$up/../e2e" e2e
fi
# The native client requires Memgraph's CMake targets and Bolt libraries.
if [[ -n ${MG_NATIVE_BUILD:-} ]]; then
    cmake --build "$MG_NATIVE_BUILD" --target memgraph__mgbench__client
    install -m 755 "$MG_NATIVE_BUILD/tests/mgbench/client" native/client
fi
if [[ -f "$up/workloads/resources/nodes_1m.parquet" ]]; then
    mkdir -p native/workloads/resources
    cp "$up/workloads/resources/nodes_1m.parquet" native/workloads/resources/
fi
for licenses in "$up/../../licenses" "$up/../licenses"; do
    if [[ -f "$licenses/BSL.txt" && -f "$licenses/APL.txt" ]]; then
        mkdir licenses
        cp "$licenses"/{BSL,APL}.txt licenses/
        break
    fi
done
patch --batch --fuzz=0 -p1 < "$src/mgbench.patch"
cp "$src"/{catalog.py,host_config.py,calibration.py,data_cache.py,isolation.py,import_data.py,native_export.py,search_indexes.py,datasets.py,engines.py,telemetry.py,upstream_suite.py,test_upstream.py,layout.py,paired.py,graph_crud.py,fixture.py,plan.py,suite.py,report.py,verify.py,dashboard.py,test_suite.py,UPSTREAM} "$src/../crud/cases.tsv" "$src/run.sh" .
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
"${py[@]}" test_upstream.py
(cd native && sha256sum -c --quiet "$src/mgbench.sha256" "$src/native.sha256")
