#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
mkdir -p build/prior
if test -s baseline.tar.gz;then
 tar -xzf baseline.tar.gz -C build/prior
else
 git -C ../.. archive 571e377 src include sql pgadj.control | tar -x -C build/prior
fi
for mode in old new;do
 root=../..
 lib=pgadj
 if [[ $mode == old ]];then root=build/prior;lib=prior;fi
 python3 instrument.py "$mode"
 cc -fPIC -Wl,-Bsymbolic -shared -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare \
  -I"build/$mode" -I"$root/include" -isystem "$PG18_INCLUDE" "build/$mode/"{node,scan}.c \
  "$root/src/storage/"{page,pool,store,rxd,dense}.c "$root/src/access/"*.c -o "build/$lib.so"
 objdump -R "build/$lib.so" > "build/$lib.relocations"
 ! grep -E ' (stream_init|stream_batch|lookup_route|g1_vertex|adj_unpack_group)(@|$)' "build/$lib.relocations" || exit 1
done
if ! test -s build/1.e;then
 for item in {0,1}.{v,e};do cp "${SF1_BUILD:-../g1/build}/$item" build/;done
fi
