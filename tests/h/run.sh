#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
python3 ../../cypher/build.py ../../sql/pgadj_cypher--0.8.0.sql
bash ../build.sh normal
taskset -c 0,1 bash cluster.sh "${1:-smoke}"
