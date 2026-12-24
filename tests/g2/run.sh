#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
for m in "$@"; do
 tag=p
 if [[ ${G2_TOPOLOGY:-0} == 1 ]];then tag=t;fi
 taskset -c 0,1 bash pg.sh "$m" >"build/$tag$m.log" 2>&1 || { tail -24 "build/$tag$m.log"; exit 1; }
done
