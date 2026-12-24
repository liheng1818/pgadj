#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${PGADJ_J8_SO:?build J8 at aa98128 first}"
test -f "$PGADJ_J8_SO"
versions=(J9 J8 J8 J9)
for idx in 0 1 2 3; do
    version=${versions[$idx]}
    lib=../../build/pgadj.so
    if [[ "$version" == J8 ]];then lib=$PGADJ_J8_SO;fi
    J9_RECHECK_LIB="$lib" bash cluster.sh restart
    bash cluster.sh recheck.py "$version" "$idx"
done
