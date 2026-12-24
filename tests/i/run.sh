#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
taskset -c 0,1 bash cluster.sh "$@"
