set -eu
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
cd ../..
bash tests/run.sh g8 >build/g8.log 2>&1 || { tail -14 build/g8.log;exit 1; }
tail -9 build/g8.log
cp build/g8.json tests/g8/results/accept-$1.json
cp build/checksums-g8.txt tests/g8/results/checksums-accept-$1.txt
taskset -c 0,1 bash tests/g8/cluster.sh "$1"
