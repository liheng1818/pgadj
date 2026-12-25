#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
: "${L3_SO:?supply measured L3 dynamic library}"
for i in 0 1 2 3;do
    so=../../build/pgadj.so
    if [[ $i = 1 || $i = 2 ]];then so=$L3_SO;fi
    K_RECHECK_LIB="$so" bash build/cluster.sh restart
    bash build/cluster.sh crossover.py "$i"
done
