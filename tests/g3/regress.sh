#!/bin/bash
# Run after completion of the paired experiments, from an isolated copy.
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
cd ../..
export G3_INPUT="$PWD/tests/g3/build"
for t in g3 g2 g2filter normal vm f1 f2 node rxd dense f3;do
 echo "Running $t"
 taskset -c 0,1 bash tests/run.sh "$t" >"build/$t.log" 2>&1 || { tail -14 "build/$t.log";exit 1; }
 cp build/{"$t".json,checksums-"$t".txt} tests/g3/results/
done
