#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=p$1
if [[ ${G7_REPEAT:-0} == 1 ]];then test "$1" == t0 || test "$1" == t1;mode=repeat${1:1};fi
if [[ ${G7_REPEAT:-0} == 2 ]];then test "$1" == t1;mode=long1;fi
if [[ ${G7_REPEAT:-0} == 3 ]];then [[ "$1" == t[01] ]];mode=confirm${1:1};fi
target=results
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
# Hard-link only the pristine PG installation; fall back to normal copies
# across devices or when the install tree belongs to a different user.
for part in lib share;do
    dir=$PG18_PREFIX/$part/postgresql/18
    dest=$PGHOST/usr/$part/postgresql/18
    if [[ -O "$dir" && $(stat -c %d "$dir") == $(stat -c %d "$dest") ]];then
        cp -al "$dir/." "$dest/"
    else
        cp -a --reflink=auto "$dir/." "$dest/"
    fi
done
test ! -e "$lib/pgadj.so" && test ! -e "$lib/prior.so" || exit 1
cp ../../build/pgadj.so build/prior.so "$lib/"
test ! -e "$ext/pgadj.control" && test ! -e "$ext/pgadj--0.9.0.sql" || exit 1
cp ../../pgadj.control ../../sql/pgadj--0.9.0.sql "$ext/"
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
max_wal_size='48MB'
jit=off
CONF
"$bin/pg_ctl" -w -D "$PGDATA" -l "$PGHOST/log" start
if [[ $1 == t[01] ]];then python3 -u topology.py "${1:1}";else python3 -u pg.py "$1";fi
"$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
"$bin/pg_checksums" --check -D "$PGDATA" > "$target/checksums-$mode.txt"
cat "$target/checksums-$mode.txt"
