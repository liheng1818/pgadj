#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
mode=${1:-all}
[[ $mode =~ ^(all|native|sf1)$ ]] || exit 2
if [[ $mode != native ]];then
    python3 ../../cypher/build.py ../../sql/pgadj_cypher--0.8.0.sql
fi
bash ../build.sh normal
if [[ $mode != sf1 ]];then taskset -c 0,1 bash cluster.sh native; fi
if [[ $mode != native ]];then bash sf1.sh 1 2 3; fi
