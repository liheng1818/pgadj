#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ../g1/env.sh
for spec in one:629a8c5 two:b6c0f5e;do
 name=${spec%:*};sha=${spec#*:}
 dest=build/$name
 mkdir -p "$dest/tests/g1/build"
 if [ -e "$name.tar.gz" ];then tar -xzf "$name.tar.gz" -C "$dest"
 else git -C ../.. archive "$sha" src include sql pgadj.control |tar -xf - -C "$dest";fi
 cp ../g1/{probe.inc,mkprobe.py,compile.sh} "$dest/tests/g1/"
done
(
 cd build/one/tests/g1
 python3 mkprobe.py
 sed -i 's/"pgadj.enable_vm"/"g1base.enable_vm"/' build/scan.c
 sed -e '/^python3 mkprobe.py/d' -e 's/-fPIC/-fPIC -Wl,-Bsymbolic/' compile.sh|bash -eu
)
cp build/one/tests/g1/build/pgadj.so build/g1base.so
mkdir -p build/two/tests/g2/build
(
 cd build/two/tests/g2
 cp ../../../g1base.so build/
 bash ../../../../../g2/compile.sh
)
cp build/two/tests/g2/build/pgadj.so build/g2base.so
bash ../g2/compile.sh
if [[ -n "${SF1_BUILD:-}" ]];then
 for item in {0,1}.{v,e};do cp -l "$SF1_BUILD/$item" build/ || cp "$SF1_BUILD/$item" build/; done
elif ! test -s build/1.e;then
 mkdir -p build/data/{build,results}
 (cd build/data;ln -sfn ../../../g1/ref ref;python3 ../../../g1/prep.py)
 cmp build/data/results/work.json ../g1/results/work.json
 for m in 0 1;do
   cmp build/data/results/input$m.json ../g1/results/input$m.json
   mv build/data/build/$m.{v,e} build/
   rm build/data/build/$m.{nodes,rels}
 done
fi
