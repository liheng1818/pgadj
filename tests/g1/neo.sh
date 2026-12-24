#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [ "${PGADJ_NEO_CHILD:-}" != 1 ];then exec python3 neo_reap.py "$@";fi
source ./env.sh
lab="$PWD/build/neo$1"
export NEO4J_CONF=$lab/conf
test -f "$NEO4J_CONF/neo4j.conf" && test -d "$lab/data/databases/neo4j" || exit 1
cp build/walk.jar "$lab/plugins/"
python3 -c 'import socket;s=socket.socket();s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);s.bind(("127.0.0.1",7764));s.close()'
"$NEO4J_HOME/bin/neo4j" start >"$lab/start.log" 2>&1 || { cat "$lab/start.log";exit 1; }
stop(){
 local pid=$(cat "$lab/run/neo4j.pid")
 if [[ $pid =~ ^[0-9]+$ ]] && grep -aqF "$NEO4J_CONF" /proc/$pid/cmdline; then
   kill -TERM "$pid"
   for i in {1..60}; do test -d "/proc/$pid" || return 0; sleep 1; done
 fi
 "$NEO4J_HOME/bin/neo4j" stop >"$lab/stop.log" 2>&1
}
trap stop EXIT
python3 -u neo.py "$1"
