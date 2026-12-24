#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
mkdir -p build/g7 results
if test -s baseline.tar.gz;then tar -xzf baseline.tar.gz -C build/g7
else git -C ../.. archive 9826e2a src include sql tests/build.sh |tar -x -C build/g7;fi
bash build/g7/tests/build.sh normal
bash ../build.sh normal
for ext in v e;do test -f build/1.$ext || cp ../ldbcprops/build/1.$ext build/;done
sha256sum build/g7/build/pgadj.so ../../build/pgadj.so >results/libraries.txt
