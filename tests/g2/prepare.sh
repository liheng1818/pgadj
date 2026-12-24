#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
mkdir -p build/base/tests/g1
if [[ ! -s build/base/src/storage/node.c ]];then
 if [[ -f base.tar.gz ]];then tar -xzf base.tar.gz -C build/base
 else git -C ../.. archive 629a8c5 src include |tar -C build/base -xf -;fi
fi
cp ../g1/{mkprobe.py,probe.inc,compile.sh} build/base/tests/g1/
(
 cd build/base/tests/g1
 mkdir -p build results
 python3 mkprobe.py
 sed -i 's/"pgadj.enable_vm"/"g1base.enable_vm"/' build/scan.c
 sed -e '/^python3 mkprobe.py/d' -e 's/-fPIC/-fPIC -Wl,-Bsymbolic/' compile.sh | bash -eu
)
cp build/base/tests/g1/build/pgadj.so build/g1base.so
mkdir -p build/input
(
 cd build/input
 ln -sfn ../../../g1/ref ref
 mkdir -p build results
 python3 ../../../g1/prep.py
)
cmp build/input/results/work.json ../g1/results/work.json
for m in 0 1; do
 cmp build/input/results/input$m.json ../g1/results/input$m.json
 mv build/input/build/$m.{v,e} build/
 rm build/input/build/$m.{nodes,rels}
done
