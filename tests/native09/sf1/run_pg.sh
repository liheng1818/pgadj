#!/usr/bin/env bash
# Use a pristine new disposable directory for each engine, outside the checkout.
set -euo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
engine=${1:?pg09 or l5}
[[ $engine == pg09 || $engine == l5 ]]
: "${SF1_DIR:?absolute path to 31 SF1 csv.zst inputs}"
: "${PG18_PREFIX:?pristine PG18 installation prefix}"
: "${PG18_INCLUDE:?PG18 server headers}"
: "${LAB_ROOT:?directory containing v/bin/python3 and libs}"
[[ -d "$SF1_DIR" && $SF1_DIR == /* && ! -e tests && ! -e base ]]
lab=$PWD
harness=$root/tests/native09/sf1
git -C "$root" archive HEAD tests/k/{cluster.sh,load_core.py,attributes.py} tests/i \
  tests/ldbcprops/env.sh tests/l5/{index_l4.py,setup_l4.py,mapping.sql} \
  tests/h/queries tests/l3/queries | tar -x
mkdir base
ref=HEAD
write=pg09
if [[ $engine == l5 ]]; then
  ref=e76f214c45fe9b6887a7b09469e3161ee8fe1a41
  write=pg
fi
git -C "$root" archive "$ref" src include Makefile pgadj.control sql tests/build.sh |tar -xC base
(cd base && bash tests/build.sh normal)
if [[ ${PGADJ_I_CONTROLS:-0} == 1 ]]; then
  [[ $engine == pg09 ]]
  mkdir hbase
  git -C "$root" archive 0fa7e186bfef78d47d6bc563ea66424c388aee28 src include Makefile pgadj.control sql tests/build.sh |tar -xC hbase
  (cd hbase && bash tests/build.sh normal)
  hlib=$lab/hbase/build/pgadj.so
  mkdir gbase
  git -C "$root" archive c78d3c9386648284175cc21a0c7908a76dfdea32 src include Makefile pgadj.control sql tests/build.sh |tar -xC gbase
  (cd gbase && bash tests/build.sh normal)
  glib=$lab/gbase/build/pgadj.so
  source "$harness/i/recheck.sh"
fi
export L_EXTENSION_ROOT=$lab/base K_RECHECK_LIB=$lab/base/build/pgadj.so
cd tests/l5
mkdir build results
sha256sum "$K_RECHECK_LIB" | cut -d' ' -f1 > results/library.sha256
ln -s ../k/load_core.py .
ln -s ../k/attributes.py .
(cd ../i && python3 verify_input.py) |tee results/verify.log
# Run K's loader with the L5 model and reserve space, exactly as L5 does.
sed 's@cd "$(dirname "$0")"@cd "$(dirname "$0")/.."@;s@exec taskset -c 0,1 bash cluster.sh@exec taskset -c 0,1 bash build/cluster.sh@' ../k/cluster.sh >build/cluster.sh
cluster() { bash build/cluster.sh "$@"; }
stop_cluster() {
  if [[ -e build/data/postmaster.pid ]]; then cluster stop; fi
}
trap stop_cluster EXIT
cluster init 2>&1 |tee build/newload.log
cluster index_l4.py |tee build/newindex.log
cluster setup_l4.py
cluster attributes.py
cluster restart
cluster "$harness/bind_suite.py" read
cluster "$harness/reads.py" "$engine" probe |tee "results/$engine-probe.log"
cluster "$harness/reads.py" "$engine" bench |tee "results/$engine-reads.log"
if [[ $engine == pg09 ]]; then
  cluster "$harness/reads.py" legacy09 bench |tee results/legacy09-reads.log
  if [[ ${PGADJ_I_CONTROLS:-0} == 1 ]]; then
    control_reads
  fi
  if [[ ${PGADJ_H_CONTROLS:-0} == 1 ]]; then
    cluster "$harness/h/paired.py" |tee results/paired.log
  fi
fi
cluster "$harness/bind_suite.py" write
cluster "$root/tests/l5/bench_write.py" "$write" 10 sf1 |tee "results/$engine-write.log"
if [[ ${PGADJ_I_CONTROLS:-0} == 1 ]]; then
  control_writes
  control_commits
fi
stop_cluster
trap - EXIT
grep -q 'Bad checksums:  0' results/checksums.txt
