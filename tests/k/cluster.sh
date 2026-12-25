#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
export PYTHONPATH=$PWD/../i
root=$PWD
base=${L_EXTENSION_ROOT:-../..}
version=$(awk -F"'" '/^default_version/ {print $2}' "$base/pgadj.control")
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
if [[ ${K_TASKSET:-0} == 0 ]]; then export K_TASKSET=1;exec taskset -c 0,1 bash cluster.sh "$@";fi
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=${1:-smoke}
bin=$root/build/usr/lib/postgresql/18/bin
lib=$root/build/usr/lib/postgresql/18/lib
ext=$root/build/usr/share/postgresql/18/extension
export PGHOST=$root/build PGPORT=5961 PGDATABASE=postgres PGDATA=$root/build/data
unset PGUSER PGSERVICE PGPASSWORD PGHOSTADDR PGOPTIONS
if [[ "$mode" == init ]];then
 test ! -e build/usr
 mkdir -p build/usr/{lib,share}/postgresql
 for part in lib share;do
    src="$PG18_PREFIX/$part/postgresql/18"
    dest="$root/build/usr/$part/postgresql"
    if [[ -O "$src" && $(stat -c %d "$src") == $(stat -c %d "$dest") ]];then
        cp -al "$src" "$dest/"
    else
        cp -a --reflink=auto "$src" "$dest/"
    fi
 done
 test ! -e "$lib/pgadj.so" && test ! -e "$ext/pgadj.control" && test ! -e "$ext/pgadj--$version.sql" || exit 1
 "$bin/initdb" --wal-segsize=4 --no-locale --encoding=UTF8 -A trust -D "$PGDATA" > build/init.log
 cat >> "$PGDATA/postgresql.conf" <<CONF
listen_addresses=''
unix_socket_directories='$PGHOST'
port=$PGPORT
shared_buffers='1GB'
work_mem='32MB'
maintenance_work_mem='192MB'
min_wal_size='12MB'
max_wal_size='32MB'
max_parallel_workers_per_gather=0
jit=off
wal_compression=on
CONF
 mktemp -d /dev/shm/i-sort-XXXXXX > build/tmpdir
 ln -s "$SF1_DIR" build/input
 for f in manifest.json cases.json neo-answers.json;do test -f "$f" || ln -s "../i/$f" "$f";done
 c++ -O3 ../i/map.cpp -o build/map
fi
if [[ "$mode" == stop || "$mode" == restart ]];then
 "$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
 if [[ "$mode" == stop ]];then "$bin/pg_checksums" --check -D "$PGDATA" |tee results/checksums.txt;exit;fi
fi
if [[ "$mode" == init || "$mode" == restart ]];then
 test ! -e "$PGDATA/postmaster.pid"

 if [[ "$mode" == restart ]];then
    for f in "$lib/pgadj.so" "$ext/pgadj.control" "$ext/pgadj--$version.sql";do test ! -L "$f" && test "$(stat -c %h "$f")" = 1; done
 fi
 cp "${K_RECHECK_LIB:-../../build/pgadj.so}" "$lib/pgadj.so"
 cp "$base/pgadj.control" "$base/sql/pgadj--$version.sql" "$ext/"
 taskset -c 0,1 "$bin/pg_ctl" -w -D "$PGDATA" -l "$root/build/server.log" start
fi
if [[ "$mode" == init ]];then python3 -B -u load_core.py;elif [[ "$mode" != restart ]];then python3 -B -u "$@";fi
