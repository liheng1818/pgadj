#!/usr/bin/env bash
# Private runner. bench.py owns path, port, case and scale validation.
set -euo pipefail
umask 077
W=$PWD/work
D=$W/neo
tools=$ROOT/tools
export NEO4J_HOME=$D NEO4J_CONF=$D/conf
client=(taskset -c "$CLIENT_CPU" java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=1 -Xmx1400m -cp "$CP")
server=(taskset -c "$DB_CPUS")
orders=(pg neo)
if [[ "$FIRST" == neo ]]; then orders=(neo pg); fi
reverse_order() { orders=("${orders[1]}" "${orders[0]}"); }
tool() { "$PYTHON" -u "$tools/$1.py" "${@:2}"; }

prepare_linkbench() {
  sed -e 's/com.facebook.LinkBench.LinkStoreMysql/Dump/g' -e 's/^loaders = .*/loaders = 1/' \
    "$LINKBENCH_HOME/config/LinkConfigMysql.properties" > work/load.properties
  printf '\nmaxid1 = %s\nload_random_seed = 51712\n' "$((LB_NODES+1))" >> work/load.properties
  "${client[@]}" com.facebook.LinkBench.LinkBenchDriver -c work/load.properties -l >raw/generate.log 2>&1
  test "$(wc -l <work/nodes.tsv)" -eq "$LB_NODES"
  test -s work/edges.tsv
  mkdir work/import
  ln work/nodes.tsv work/import/nodes.tsv
  { seq "$LB_NODES"; cut -f3 work/edges.tsv; } | LC_ALL=C sort -T "$W" -nu >work/import/keys.tsv
  touch work/import/edge{0,1}.tsv
  awk -F'\t' '{print > ("work/import/edge" ($2-123456789) ".tsv")}' work/edges.tsv
  wc -l work/*.tsv
}

prepare_ldbc() {
  tool queryfiles
  mkdir -p work/driver
  if [[ -d work/source/parameters ]]; then
    ln -s "$W/source/parameters" work/driver/parameters
    ln -s "$W/source/streams" work/streams
  else
    # Upstream path curation replaces a factor table. Give it a private copy.
    manual=True
    if ((CSV_INPUTS)); then
      tool csv_inputs >raw/csv-inputs.log 2>&1
      ln -s "$W/projection" work/source/parquet
      manual=False
    fi
    cp -rL work/source/factors work/factors
    git -C "$CACHE/src/driver" archive HEAD paramgen scripts | tar -xf - -C work/driver
    mkdir -p work/driver/parameters
    (cd work/driver/paramgen && "$PYTHON" -u paramgen.py --raw_parquet_dir "$W/source/parquet/" \
        --factor_tables_dir "$W/factors/" --time_bucket_size_in_days 1 \
        --generate_short_query_parameters "$manual" --threshold_values_path paramgen_window_values.json) >raw/paramgen.log 2>&1
    if ((CSV_INPUTS)); then tool manual_ids; fi
    (cd work/driver/scripts && "$PYTHON" -u create_update_streams.py --raw_parquet_dir "$W/source/parquet/" \
        --output_dir "$W/streams" --batch_size_in_days "$BATCH_DAYS") >raw/streams.log 2>&1
  fi
  tool params >raw/params.log
  tool make_snb >raw/convert.log 2>&1
  cat work/sf/counts.json
}

if [[ $1 == prepare ]]; then
  "prepare_$SUITE"
  exit
fi

cleanup() {
  set +e
  if [[ -n ${monitor:-} ]]; then touch work/stop.monitor; wait "$monitor"; fi
  if [[ -f $D/run/neo4j.pid ]]; then "$D/bin/neo4j" stop >>raw/neo-start.log 2>&1; fi
  if [[ -f $W/db/postmaster.pid ]]; then pg_ctl -D "$W/db" -m fast -w stop; fi
}
trap cleanup EXIT
trap 'exit 130' INT TERM
mkdir -p "$D"/{plugins,data,run,logs}
cp -r "$NEO_DIST/bin" "$NEO_DIST/conf" "$D/"
ln -s "$NEO_DIST/lib" "$D/lib"
if [[ $SUITE == linkbench ]]; then mv work/import "$D/import"; else mkdir "$D/import"; fi
# Supply a private, loopback-only configuration, even if the distribution was previously configured.
grep '^server.jvm.additional=' "$NEO_DIST/conf/neo4j.conf" | grep -v 'ActiveProcessorCount' >"$D/conf/neo4j.conf"
cat >>"$D/conf/neo4j.conf" <<CONF
server.directories.import=import
server.bolt.enabled=true
server.http.enabled=false
server.https.enabled=false
server.default_listen_address=127.0.0.1
server.bolt.listen_address=127.0.0.1:$BOLT_PORT
server.bolt.advertised_address=127.0.0.1:$BOLT_PORT
server.memory.heap.initial_size=1g
server.memory.heap.max_size=${BENCH_HEAP:-3000m}
server.memory.pagecache.size=${BENCH_PAGECACHE:-2g}
dbms.security.auth_enabled=false
dbms.usage_report.enabled=false
server.jvm.additional=-XX:ActiveProcessorCount=$DB_CORES
CONF
initdb -U "$PGUSER" -D "$W/db" -A trust -E UTF8 --locale=C --no-instructions >raw/initdb.log
cat >>"$W/db/postgresql.conf" <<CONF
listen_addresses='127.0.0.1'
port=$PGPORT
unix_socket_directories=''
shared_buffers='${BENCH_BUFFERS:-2GB}'
work_mem='32MB'
maintenance_work_mem='512MB'
max_wal_size='2GB'
jit=off
max_parallel_workers_per_gather=0
track_io_timing=on
fsync=on
synchronous_commit=on
full_page_writes=on
CONF
"${server[@]}" pg_ctl -D "$W/db" -l "$PWD/raw/postgres.log" -w start
if [[ $SUITE == ldbc ]]; then
  createdb snb
  capacity=$("$PYTHON" -c 'import json,math; print(max(3400000, math.ceil(json.load(open("work/sf/counts.json"))["vertices"]*1.12/100000)*100000))')
  psql -X -v ON_ERROR_STOP=1 -d snb -v capacity="$capacity" -f "$ROOT/sql/sfpg.sql" >raw/pg-load.log 2>&1
  args=()
  for i in {0..22}; do args+=("--relationships=$W/sf/e$i.header,$W/sf/e$i.csv"); done
  HEAP_SIZE=1600m "${server[@]}" "$D/bin/neo4j-admin" database import full --threads="$DB_CORES" \
    --max-off-heap-memory="${BENCH_IMPORT_MEMORY:-1500m}" --delimiter='|' --array-delimiter=';' \
    --id-type=integer --nodes="$W/sf/v.header,$W/sf/v.csv" "${args[@]}" -- neo4j >raw/neo-import.log 2>&1
else
  createdb lb
  psql -X -v ON_ERROR_STOP=1 -d lb -v nodes="$LB_NODES" -f "$ROOT/sql/lb.sql" >raw/pg-load.log 2>&1
fi
"${server[@]}" "$D/bin/neo4j" start >raw/neo-start.log 2>&1
tool neo_load >raw/neo-load.log 2>&1
"$PYTHON" -u "$tools/monitor.py" >raw/monitor.log 2>&1 &
monitor=$!

profile() {
  local op=$1 n=$2 e
  for e in "${orders[@]}"; do
    echo "$(date -u) LinkBench $e $op $n" | tee -a raw/stages.log
    "${client[@]}" Bench "$e" "$n" "$op" raw "${mode[@]}" >"raw/lb-$e-$n-$op.log" 2>&1
    tail -1 "raw/lb-$e-$n-$op.log"
    if [[ -f raw/$e-$op-$n.changed ]]; then
      tool restore "$e" "raw/$e-$op-$n.changed" >>raw/restore.log
    fi
  done
  reverse_order
}

if [[ $SUITE == linkbench ]]; then
  mode=()
  if ((SMOKE)); then mode=(smoke); fi
  for e in pg neo; do "${client[@]}" Check "$e" >"raw/check-$e.log" 2>&1; done
  if ((DIAGNOSE)); then
    tool explain
    "${client[@]}" Cross >raw/diagnose.log 2>&1
  fi
  for n in $CONCURRENCY; do profile mix "$n"; done
  if ((DO_SINGLES)); then
    orders=(pg neo)
    if [[ "$FIRST" == neo ]]; then reverse_order; fi
    for op in $SINGLES; do profile "$op" 1; done
  fi
else
  for e in pg neo; do tool pre "$e" 1 >"raw/pre-$e.jsonl"; done
  tool valid raw/pre-pg.jsonl raw/pre-neo.jsonl >raw/preflight.txt
  tool driver_config
  for e in "${orders[@]}"; do
    echo "$(date -u) SNB Interactive v2 SF$SF $e" | tee -a raw/stages.log
    (cd "raw/snb-$e" && "${client[@]}" -Dengine="$e" org.ldbcouncil.snb.driver.Client \
      -P run.properties -rd "$PWD" >driver.log 2>&1)
  done
  tool analyze_snb raw/snb-pg raw/snb-neo
  tool snbcmp
  tool effects >raw/effects.log
  tool verify_final | tee -a raw/effects.log
fi
