#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=p$1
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
    if [[ -e "$PGHOST/log" ]];then cp "$PGHOST/log" "build/server-$mode.log";fi
    if [[ "$PGHOST" == "$root"/build/a-?????? && ! -e "$PGDATA/postmaster.pid" ]];then rm -rf -- "$PGHOST";fi
}
trap cleanup EXIT
mkdir -p "$lib" "$ext"
cp -a --reflink=auto "$PG18_PREFIX/lib/postgresql/18/." "$PGHOST/usr/lib/postgresql/18/"
cp -a --reflink=auto "$PG18_PREFIX/share/postgresql/18/." "$PGHOST/usr/share/postgresql/18/"
cp build/{pgadj,g1base,g2base}.so "$lib/"
sed 's@libdir/pgadj@libdir/g2base@g' build/two/pgadj.control > "$ext/prior.control"
cp build/two/sql/pgadj--0.8.0.sql "$ext/prior--0.8.0.sql"
cp ../../pgadj.control ../../sql/pgadj--0.8.0.sql "$ext/"
"$bin/postgres" --version
"$bin/initdb" --no-locale --encoding=UTF8 -A trust -D "$PGDATA" > "$PGHOST/init.log"
cat >> "$PGDATA/postgresql.conf" <<CONF
listen_addresses='127.0.0.1'
unix_socket_directories='$PGHOST'
port=$PGPORT
shared_buffers='128MB'
fsync=on
full_page_writes=on
synchronous_commit=on
autovacuum=on
autovacuum_naptime='60s'
log_autovacuum_min_duration=0
log_min_messages=log
max_wal_size='64MB'
jit=off
CONF
"$bin/pg_ctl" -w -D "$PGDATA" -l "$PGHOST/log" start
python3 -u pg.py "$1"
"$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
"$bin/pg_checksums" --check -D "$PGDATA" > "results/checksums-$mode.txt"
cat "results/checksums-$mode.txt"
