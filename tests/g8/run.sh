#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
for m in "$@";do
 taskset -c 0,1 bash cluster.sh "$m" >build/run-"$m".log 2>&1 || { tail -18 build/run-"$m".log;exit 1; }
 tail -11 build/run-"$m".log
done
