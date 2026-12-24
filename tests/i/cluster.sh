#!/usr/bin/env bash
# Run only with a new cluster and a private copy of the PG18 installation.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
: "${PG18_PREFIX:?use a disposable PostgreSQL 18 installation prefix}"
: "${PG18_INCLUDE:?provide PG18 server headers}"
mode=${1:-smoke}
bin=$root/build/usr/lib/postgresql/18/bin
lib=$root/build/usr/lib/postgresql/18/lib
ext=$root/build/usr/share/postgresql/18/extension
export PGHOST=$root/build PGPORT=5921 PGDATABASE=postgres PGDATA=$root/build/data
unset PGUSER PGSERVICE PGPASSWORD PGHOSTADDR PGOPTIONS
if [[ "$mode" == init ]];then
 test ! -e build/usr
 mkdir -p build/usr/{lib,share}/postgresql
 for part in lib share;do cp -a "$PG18_PREFIX/$part/postgresql/18" "build/usr/$part/postgresql/";done
 if ! test -e "$lib/plpython3.so";then
   pyhome=${PLPY_PREFIX:-$LAB_ROOT/v77/pylocal/usr}
   cp "$pyhome/lib/postgresql/18/lib/plpython3.so" "$lib/"
   cp "$pyhome/share/postgresql/18/extension"/plpython3u* "$ext/"
 fi
 "$bin/initdb" --wal-segsize=4 --no-locale --encoding=UTF8 -A trust -D "$PGDATA" > build/init.log
 cat >> "$PGDATA/postgresql.conf" <<CONF
listen_addresses=''
unix_socket_directories='$PGHOST'
port=$PGPORT
shared_buffers='1GB'
work_mem='32MB'
maintenance_work_mem='192MB'
min_wal_size='12MB'
max_wal_size='64MB'
max_parallel_workers_per_gather=0
jit=off
wal_compression=on
CONF
 mktemp -d /dev/shm/i-sort-XXXXXX > build/tmpdir
 ln -s "$SF1_DIR" build/input
 c++ -O3 map.cpp -o build/map
fi
if [[ "$mode" == stop || "$mode" == restart ]];then
 "$bin/pg_ctl" -w -D "$PGDATA" stop -m fast
 if [[ "$mode" == stop ]];then "$bin/pg_checksums" --check -D "$PGDATA" |tee results/checksums.txt;exit;fi
fi
if [[ "$mode" == init || "$mode" == restart ]];then
 test ! -e "$PGDATA/postmaster.pid"
 python3 ../../cypher/build.py ../../sql/pgadj_cypher--0.8.0.sql
 bash ../build.sh normal
 cp ../../build/pgadj.so "$lib/"
 cp ../../pgadj*.control ../../sql/pgadj*sql "$ext/"
 taskset -c 0,1 "$bin/pg_ctl" -w -D "$PGDATA" -l "$root/build/server.log" start
fi
if [[ "$mode" == init ]];then python3 -B -u load.py;elif [[ "$mode" != restart ]];then python3 -B -u "$@";fi
