#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
mkdir -p build/prior
if test -s baseline.tar.gz;then
    tar -xzf baseline.tar.gz -C build/prior
else
    git -C ../.. archive ee4ff18 src include | tar -x -C build/prior
fi
sed -i 's/"pgadj.enable_vm"/"prior.enable_vm"/' build/prior/src/storage/scan.c
cc -fPIC -shared -Wl,-Bsymbolic -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare \
    -Ibuild/prior/include -isystem "$PG18_INCLUDE" build/prior/src/{storage,access}/*.c -o build/prior.so
objdump -R build/prior.so >build/prior.reloc
! grep -E ' (stream_init|stream_batch|read_frontier|lookup_route)(@|$)' build/prior.reloc || exit 1
bash ../../tests/build.sh normal
for x in 1.v 1.e;do
    test -f build/$x || cp ../ldbcprops/build/$x build/
done
for x in input cases; do
    test -f results/$x.json || cp ../ldbcprops/results/$x.json results/
    cmp results/$x.json ../ldbcprops/results/$x.json
done
sha256sum build/prior.so ../../build/pgadj.so >results/libraries.txt
