#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${PGADJ_J10_SO:?build J10 at ef00351 first}"
test -f "$PGADJ_J10_SO"
versions=(J11 J10 J10 J11)
for idx in 0 1 2 3; do
    version=${versions[$idx]}
    lib=../../build/pgadj.so
    if [[ "$version" == J10 ]];then lib=$PGADJ_J10_SO;fi
    J11_RECHECK_LIB="$lib" bash cluster.sh restart
    bash cluster.sh recheck.py "$version" "$idx"
done
