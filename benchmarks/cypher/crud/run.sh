set -eu
export PGHOST=127.0.0.1 PGUSER=bench PGDATABASE=lb
export NEO4J_HOME=$Q/neo NEO4J_CONF=$Q/neo/conf NEO4J_SHUTDOWN_TIMEOUT=20 BOLT_URL=bolt://127.0.0.1:17706
D=$NEO4J_HOME
old=$PG_OLD_BIN
new=$PG_NEW_BIN
cleanup(){
 set +e
 for x in old new; do [ ! -f "$Q/$x/postmaster.pid" ] || "${!x}/pg_ctl" -D "$Q/$x" -m fast -w stop; done
 if [ -f "$D/run/neo4j.pid" ];then kill -TERM "$(cat "$D/run/neo4j.pid")"; fi
 date -u
}
trap cleanup EXIT
date -u
mkdir -p "$D"/{plugins,data,run,logs,import}
cp -r "$NEO_DIST/bin" "$NEO_DIST/conf" "$D/"
ln -s "$NEO_DIST/lib" "$D/lib"
grep '^server.jvm.additional=' "$NEO_DIST/conf/neo4j.conf" | grep -v 'ActiveProcessorCount' >"$D/conf/neo4j.conf"
cat >>"$D/conf/neo4j.conf" <<CONF
server.bolt.enabled=true
server.http.enabled=false
server.https.enabled=false
server.default_listen_address=127.0.0.1
server.bolt.listen_address=127.0.0.1:17706
server.memory.heap.initial_size=1g
server.memory.heap.max_size=1750m
server.memory.pagecache.size=768m
dbms.security.auth_enabled=false
dbms.usage_report.enabled=false
server.jvm.additional=-XX:ActiveProcessorCount=3
CONF
taskset -c 0-2 "$D/bin/neo4j" start > neo.log 2>&1 &
pid=$!
export PGPORT=55510
for x in old new;do
 bin="${!x}"
 "$bin/initdb" -D "$Q/$x" -U bench -A trust -E UTF8 --locale=C > "init-$x.log"
 cat >> "$Q/$x/postgresql.conf" <<CONF
listen_addresses='127.0.0.1'
port=$PGPORT
unix_socket_directories=''
shared_buffers='768MB'
work_mem='32MB'
jit=off
fsync=on
synchronous_commit=on
full_page_writes=on
max_parallel_workers_per_gather=0
CONF
 taskset -c 0-2 "$bin/pg_ctl" -D "$Q/$x" -l "$Q/$x.log" -w start
 "$bin/createdb" lb
 "$bin/psql" -X -v ON_ERROR_STOP=1 -f setup.sql > "setup-$x.log"
 "$bin/psql" -XAtc "select count(*) from pg_class c join pg_namespace n on n.oid=c.relnamespace where n.nspname='pgadj' and c.relname like 'eid_%' and c.relkind='S'"
 export PGPORT=$((PGPORT+1))
done
wait "$pid"
python3 -u - <<'PY'
from neo4j import GraphDatabase
import time, os
with GraphDatabase.driver("bolt://127.0.0.1:17706",auth=None) as d, d.session(database='neo4j') as s:
 for i in range(60):
  try: d.verify_connectivity();break
  except Exception:time.sleep(1)
 s.run('CREATE CONSTRAINT FOR (n:V) REQUIRE n.kid IS UNIQUE').consume()
 if os.environ['LOAD_CASE']!='crud':
  s.run('UNWIND range(1,65538) AS i CREATE (:V {kid:i})').consume()
  s.run('MATCH (a:V {kid:65537}),(b:V {kid:65538}) CREATE (a)-[:R {ts:0}]->(b)').consume()
  raise SystemExit(0)
 s.run('UNWIND range(1,100000) AS i CREATE (:V {kid:i,ts:i})').consume()
 for i in range(1,40001,1000):
  s.run('UNWIND range($lo,$hi) AS i MATCH (a:V {kid:i}) UNWIND range(1,25) AS j WITH a,j,1+((i-1+4*j)%40000) AS k MATCH (b:V {kid:k}) CREATE (a)-[:R {ts:j}]->(b)',lo=i,hi=i+999).consume()
  if i%10000==1: print('Neo built through',i+999)
 assert s.run('MATCH (n:V) RETURN count(n)').single()[0]==100000
 assert s.run('MATCH ()-[r:R]->() RETURN count(r)').single()[0]==1000000
PY
date -u; echo READY
if [[ $LOAD_CASE != crud ]]; then
 CP=".:$(find "$LB/lib" "$NEO_DIST/lib" -name '*.jar' | paste -sd: -)"
 java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=2 -m jdk.compiler/com.sun.tools.javac.Main -proc:none -cp "$CP" Db.java Quick.java
 taskset -c 3 java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=1 -Xmx768m -cp "$CP" -Dwarm="$WARM_MS" -Dsample="$SAMPLE_MS" Quick "$LOAD_CASE"
 exit 0
fi
ONLY_PROBE=true OUTPUT=probe.csv bash client.sh
python3 report.py --preflight
SKIP_PROBE=true bash client.sh
bash verify.sh
python3 report.py
