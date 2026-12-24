#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ./env.sh
for m in "$@"; do
 lab="$PWD/build/neo$m"
 export NEO4J_CONF=$lab/conf
 mkdir "$lab" "$lab/conf" "$lab/plugins"
 cp "$NEO4J_HOME"/conf/*.xml "$NEO4J_CONF/"
 cat > "$NEO4J_CONF/neo4j.conf" <<EOF
server.directories.data=$lab/data
server.directories.logs=$lab/logs
server.directories.run=$lab/run
server.directories.import=$lab/import
server.directories.plugins=$lab/plugins
server.bolt.listen_address=127.0.0.1:7764
server.http.enabled=false
dbms.usage_report.enabled=false
server.https.enabled=false
server.memory.heap.initial_size=512m
server.memory.heap.max_size=512m
server.memory.pagecache.size=128m
dbms.security.auth_enabled=false
dbms.security.procedures.unrestricted=bench.*
server.jvm.additional=-XX:ActiveProcessorCount=2
db.tx_log.rotation.size=16M
db.tx_log.preallocate=false
db.store.files.preallocate=false
EOF
 JAVA_OPTS='-XX:ActiveProcessorCount=2 -Dorg.neo4j.internal.blockformat.importer.NodeIdRange.maxNumberOfRanges=8 -Xmx600m -Xms64m' "$NEO4J_HOME/bin/neo4j-admin" database import full neo4j --format=block --threads=2 --max-off-heap-memory=256M --delimiter='|' --id-type=integer --report-file="$lab/import.report" --nodes="$PWD/build/$m.nodes" --relationships="$PWD/build/$m.rels" >build/import$m.log 2>&1 || { tail -30 build/import$m.log;exit 1; }
 tail -9 build/import$m.log
 du -sh "$lab/data"
done
