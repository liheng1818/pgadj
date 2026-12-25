#!/usr/bin/env bash
# Use a fresh checkout. Invoke from tests/l. Writes to results/ within this checkout.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build results
for f in load_core.py index_k.py setup.py attributes.py models.sql bench.py run.py; do
    if [[ ! -e $f ]];then ln -s "../k/$f" "$f";fi
done
# Keep relative import paths in tests/l for the private cluster launcher.
cp ../k/cluster.sh build/cluster-k.sh
sed 's@cd "$(dirname "$0")"@cd "$(dirname "$0")/.."@;s@PYTHONPATH=$PWD/../i@PYTHONPATH=$PWD:$PWD/../i@' build/cluster-k.sh >build/cluster.sh
sed -i "s@exec taskset -c 0,1 bash cluster.sh@exec taskset -c 0,1 bash build/cluster.sh@" build/cluster.sh
if [[ -n ${L_EXTENSION_ROOT:-} ]]; then
    : "${K_RECHECK_LIB:?set K_RECHECK_LIB to the matching pgadj.so}"
    sed -i 's@cp ../../pgadj.control ../../sql/pgadj--0.8.0.sql@cp "$L_EXTENSION_ROOT/pgadj.control" "$L_EXTENSION_ROOT/sql/pgadj--0.8.0.sql"@' build/cluster.sh
fi
bash build/cluster.sh init 2>&1 |tee build/newload.log
bash build/cluster.sh ../i/verify_input.py |tee results/source.log
bash build/cluster.sh index_k.py 2>&1 |tee build/newindex.log
bash build/cluster.sh setup.py
bash build/cluster.sh attributes.py
df -m .
bash build/cluster.sh restart
bash build/cluster.sh bench.py 2>&1 |tee build/bench.log
cp build/bench.log results/
df -m .
