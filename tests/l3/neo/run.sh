#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -z "${K_NEO_CPU:-}" ]];then export K_NEO_CPU=1;exec taskset -c 0,1 bash run.sh "$@";fi
export NEO4J_HOME=${NEO4J_HOME:-$(realpath ../../../../neo)}
export NEO4J_CONF=$PWD/../build/neo/conf
lab=$PWD/../build/neo
if [[ "${1:-}" == stop ]];then "$NEO4J_HOME/bin/neo4j" stop;exit;fi
if [[ "${1:-}" == start ]];then "$NEO4J_HOME/bin/neo4j" console;exit;fi
mkdir -p ../build ../results
test ! -d "$lab"
mkdir -p "$NEO4J_CONF"
cp "$NEO4J_HOME"/conf/*.xml "$NEO4J_CONF/"
cat >"$NEO4J_CONF/neo4j.conf" <<EOF
server.directories.data=$lab/data
server.directories.logs=$lab/logs
server.directories.run=$lab/run
server.directories.import=$lab/import
server.bolt.listen_address=127.0.0.1:7764
server.http.enabled=false
dbms.usage_report.enabled=false
server.https.enabled=false
server.memory.heap.initial_size=128m
server.memory.heap.max_size=1024m
server.memory.pagecache.size=1024m
dbms.security.auth_enabled=false
server.jvm.additional=-XX:ActiveProcessorCount=2
db.tx_log.rotation.size=16M
EOF
tmp=$(mktemp -d /dev/shm/neo65.XXXXXX)
trap 'if [[ "$tmp" == /dev/shm/neo65.?????? ]];then rm -rf "$tmp";fi' EXIT
export NEO_CSV="$tmp/csv"
python3 -u neo_prep.py
g++ -O3 -std=c++17 neo_map.cpp -o neo_map
./neo_map < layout
mapfile -t files <neo_args
JAVA_OPTS='-XX:ActiveProcessorCount=2 -Dorg.neo4j.internal.blockformat.importer.NodeIdRange.maxNumberOfRanges=8 -Xmx600m -Xms64m' "$NEO4J_HOME/bin/neo4j-admin" database import full neo4j --threads=2 --max-off-heap-memory=256M --delimiter='|' --quote=$'\001' --array-delimiter=';' --id-type=actual --report-file="$lab/import.report" "${files[@]}" >../build/import.log 2>&1
du -sh "$lab/data";df -m .
