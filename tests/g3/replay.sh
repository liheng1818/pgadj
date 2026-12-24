#!/bin/bash
# Clone *stopped* SF1 imports. Never start a JVM against the reference directory.
set -euo pipefail
cd "$(dirname "$0")"
export LAB_ROOT=${LAB_ROOT:-$(realpath ../../..)}
source ../g1/env.sh
ref=${G1_BUILD:-$LAB_ROOT/pgadj08-g1/tests/g1/build}
dir=$(mktemp -d "$PWD/build/neo-XXXXXX")
mkdir -p "$dir"/{build,results}
cp ../g1/{neo.py,neo.sh,neo_reap.py,run-neo.sh,measure.py,env.sh} "$dir/"
cp ../g1/results/{work,input0,input1}.json "$dir/results/"
cp "$ref/walk.jar" "$dir/build/"
for m in "$@"; do
 test ! -e "$ref/neo$m/run/neo4j.pid"
 lab="$dir/build/neo$m"
 mkdir -p "$lab/plugins"
 cp -a "$ref/neo$m/"{conf,data} "$lab/"
 sed -i "s|=$ref/neo$m/|=$lab/|g" "$lab/conf/neo4j.conf"
 grep -Fx "server.directories.data=$lab/data" "$lab/conf/neo4j.conf"
 (cd "$dir"; bash run-neo.sh "$m")
 cp "$dir/results/neo$m.json" results/
 test ! -e "$lab/run/neo4j.pid"
 rm -rf -- "$lab"
done
