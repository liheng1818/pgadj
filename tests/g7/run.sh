#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
sha256sum -c results/libraries.txt
for m in "$@";do
    taskset -c 0,1 bash pg.sh "$m" >build/test-"$m".log 2>&1 || { tail -20 build/test-"$m".log;exit 1; }
    tail -9 build/test-"$m".log
done
