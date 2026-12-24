#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${PGADJ_J9_SO:?build J9 at 03092ff first}"
test -f "$PGADJ_J9_SO"
versions=(J10 J9 J9 J10)
for idx in 0 1 2 3; do
    version=${versions[$idx]}
    lib=../../build/pgadj.so
    if [[ "$version" == J9 ]];then lib=$PGADJ_J9_SO;fi
    J10_RECHECK_LIB="$lib" bash cluster.sh restart
    bash cluster.sh recheck.py "$version" "$idx"
done
