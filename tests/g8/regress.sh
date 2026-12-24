#!/bin/bash
set -eu
cd "$(dirname "$0")"
source ../g1/env.sh
cd ../..
export G3_INPUT=${G3_INPUT:-$PWD/tests/g4/build}
for t in "$@";do
 echo "Running $t"
 taskset -c 0,1 bash tests/run.sh "$t" >"build/$t.log" 2>&1 || { tail -14 "build/$t.log";exit 1; }
 cp build/{"$t".json,checksums-"$t".txt} tests/g8/results/
done
