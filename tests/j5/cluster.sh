#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=${1:-smoke}
target=results
PGHOST=$(mktemp -d "$PWD/build/a-XXXXXX")
export PGHOST
export PGPORT=5929 PGDATABASE=postgres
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
cp ../../build/pgadj.so "$lib/"
test ! -e "$ext/pgadj.control" && test ! -e "$ext/pgadj--0.9.0.sql" || exit 1
cp ../../pgadj.control ../../sql/pgadj--0.9.0.sql "$ext/"
if [[ "$mode" != native ]];then
    pyhome=${PLPY_PREFIX:-$LAB_ROOT/v77/pylocal/usr}
    if ! test -e "$lib/plpython3.so";then
        cp -n "$pyhome/lib/postgresql/18/lib/plpython3.so" "$lib/"
        cp -n "$pyhome/share/postgresql/18/extension"/plpython3u* "$ext/"
    fi
    cp -n ../../pgadj_cypher.control ../../sql/pgadj_cypher--0.8.0.sql "$ext/"
fi
"$bin/postgres" --version
"$bin/initdb" --wal-segsize=1 --no-locale --encoding=UTF8 -A trust -D "$PGDATA" > "$PGHOST/init.log"
cat >> "$PGDATA/postgresql.conf" <<CONF
listen_addresses=''
unix_socket_directories='$PGHOST'
port=$PGPORT
shared_buffers='512MB'
fsync=on
full_page_writes=on
synchronous_commit=on
autovacuum=off
autovacuum_naptime='60s'
log_autovacuum_min_duration=0
log_min_messages=warning
min_wal_size='16MB'
max_wal_size='128MB'
jit=off
CONF
"$bin/pg_ctl" -w -D "$PGDATA" -l "$PGHOST/log" start
python3 -B -u "$mode.py"
if [[ "$mode" == sf1 ]];then python3 -B -u compare.py; fi
"$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
"$bin/pg_checksums" --check -D "$PGDATA" > "$target/checksums-$mode.txt"
cat "$target/checksums-$mode.txt"
