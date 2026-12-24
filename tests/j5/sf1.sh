#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
for n in "${@:-}";do
    [[ $n =~ ^[123]$ ]]
    taskset -c 0,1 bash cluster.sh sf1
    mkdir -p "results/run$n"
    mv results/{plans.json,rotating.json,samples.json,checksums-sf1.txt,load.json} "results/run$n/"
done
