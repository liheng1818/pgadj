#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=${1:-lab}
if [[ $mode != g8 && $mode != g7 && $mode != g6 && $mode != g5 && $mode != g4 && $mode != g3 && $mode != g2filter && $mode != g2 && $mode != f3 && $mode != f2 && $mode != f1 && $mode != normal && $mode != lab && $mode != node && $mode != rxd && $mode != dense && $mode != degree && $mode != wide && $mode != vm && $mode != vmbench && $mode != vmcoverage ]]; then exit 2;fi
if [[ $mode == g8 || $mode == g7 || $mode == g6 || $mode == g5 || $mode == g4 || $mode == g3 || $mode == g2filter || $mode == g2 || $mode == degree || $mode == wide || $mode == vm || $mode == vmbench || $mode == vmcoverage ]]; then tests/build.sh normal; else tests/build.sh "$mode"; fi
PGHOST=$(mktemp -d "$PWD/build/a-XXXXXX")
export PGHOST
export PGPORT=5981 PGDATABASE=postgres
export PGDATA="$PGHOST/data"
unset PGUSER PGSERVICE PGPASSWORD PGHOSTADDR PGOPTIONS
bin="$PGHOST/usr/lib/postgresql/18/bin"
lib="$PGHOST/usr/lib/postgresql/18/lib"
ext="$PGHOST/usr/share/postgresql/18/extension"
cleanup() {
    if [[ -e "$PGDATA/postmaster.pid" ]];then "$bin/pg_ctl" -w -D "$PGDATA" stop -m fast || return 1; fi
    if [[ -e "$PGHOST/log" ]];then cp "$PGHOST/log" build/last-server.log;fi
    if [[ "$PGHOST" == "$root"/build/a-?????? && ! -e "$PGDATA/postmaster.pid" ]];then rm -rf -- "$PGHOST";fi
}
trap cleanup EXIT
mkdir -p "$lib" "$ext"
cp -a --reflink=auto "$PG18_PREFIX/lib/postgresql/18/." "$PGHOST/usr/lib/postgresql/18/"
cp -a --reflink=auto "$PG18_PREFIX/share/postgresql/18/." "$PGHOST/usr/share/postgresql/18/"
cp build/pgadj.so "$lib/"
cp pgadj.control sql/pgadj--0.9.0.sql "$ext/"
"$bin/postgres" --version
"$bin/initdb" --no-locale --encoding=UTF8 -A trust -D "$PGDATA" > "$PGHOST/init.log"
cat >> "$PGDATA/postgresql.conf" <<CONF
listen_addresses=''
unix_socket_directories='$PGHOST'
port=$PGPORT
shared_buffers='32MB'
fsync=on
full_page_writes=on
synchronous_commit=on
autovacuum=on
autovacuum_naptime='1s'
log_autovacuum_min_duration=0
log_min_messages=log
max_wal_size='128MB'
jit=off
CONF
"$bin/pg_ctl" -w -D "$PGDATA" -l "$PGHOST/log" start
if [[ "$mode" == normal ]];then
    python3 -u tests/normal.py
elif [[ "$mode" == wide ]];then
    python3 -u tests/degree.py W64
elif [[ "$mode" == g8 || "$mode" == g7 || "$mode" == g6 || "$mode" == g5 || "$mode" == g4 || "$mode" == g3 || "$mode" == g2filter || "$mode" == g2 || "$mode" == f3 || "$mode" == f2 || "$mode" == f1 || "$mode" == degree || "$mode" == dense || "$mode" == vm || "$mode" == vmbench || "$mode" == vmcoverage ]];then
    python3 -u "tests/$mode.py"
elif [[ "$mode" == rxd ]];then
    python3 -u tests/rxd.py
elif [[ "$mode" == node ]];then
    python3 -u tests/node.py
else
    python3 -u tests/accept.py
fi
"$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
"$bin/pg_checksums" --check -D "$PGDATA" > "build/checksums-$mode.txt"
cat "build/checksums-$mode.txt"
