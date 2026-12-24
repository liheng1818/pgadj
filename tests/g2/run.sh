#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
for m in "$@"; do
 taskset -c 0,1 bash pg.sh "$m" >"build/p$m.log" 2>&1 || { tail -24 "build/p$m.log"; exit 1; }
done
