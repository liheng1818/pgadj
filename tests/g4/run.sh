#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
prefix=p
if [[ ${G4_REVERSE:-0} == 1 ]];then prefix=reverse;fi
for m in "$@";do
 taskset -c 0,1 bash pg.sh "$m" > "build/$prefix$m.log" 2>&1 || { tail -15 "build/$prefix$m.log";exit 1; }
 tail -6 "build/$prefix$m.log"
done
