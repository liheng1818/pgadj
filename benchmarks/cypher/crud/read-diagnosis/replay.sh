#!/usr/bin/env bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
: "${PG_OLD_BIN:?Set PG_OLD_BIN}"
: "${PG_NEW_BIN:?Set PG_NEW_BIN}"
: "${NEO_DIST:?Set NEO_DIST}"
: "${LB:?Set LB}"
export D=${1:?supply a new absolute scratch directory}
[[ "$D" == /* ]] || exit 2
mkdir -m 700 "$D"
cp "$src"/{Paired.java,phase.sh,plans.py,plans-diff.py,stats.py,inside.py,inside4.py} "$D/"
cp "$src"/../{Crud.java,Db.java,cases.tsv,setup.sql} "$D/"
cd "$D"
export PGHOST=127.0.0.1 PGUSER=bench PGDATABASE=lb
old="$PG_OLD_BIN"
new="$PG_NEW_BIN"
stopall(){
 for dir in a b; do
   if [ -f "$D/$dir/postmaster.pid" ];then "$old/pg_ctl" -D "$D/$dir" -m fast -w stop;fi
 done
}
trap stopall EXIT
start(){
 taskset -c 0-2 "$1/pg_ctl" -D "$D/$2" -w -l "$D/$2.log" start
}
date -u
sha256sum "$old/postgres" "$new/postgres" "$("$old/pg_config" --pkglibdir)/pgadj.so" "$("$new/pg_config" --pkglibdir)/pgadj.so" >sha256.txt
for tag in a b; do
 if [ "$tag" = a ]; then bin=$old; export PGPORT=55610; else bin=$new; export PGPORT=55611; fi
 "$bin/initdb" -D "$D/$tag" -U bench -A trust -E UTF8 --locale=C >init-$tag.txt
 cat >>"$D/$tag/postgresql.conf" <<CONF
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
autovacuum=off
checkpoint_timeout='30min'
shared_preload_libraries='pg_stat_statements'
pg_stat_statements.track=top
track_io_timing=on
CONF
 start "$bin" "$tag"
 "$bin/createdb" lb
 "$bin/psql" -X -v ON_ERROR_STOP=1 -f setup.sql >setup-$tag.txt
 "$bin/psql" -X -v ON_ERROR_STOP=1 >vac-$tag.txt <<'SQL'
CREATE EXTENSION pg_stat_statements;
VACUUM (FREEZE, ANALYZE) v;
VACUUM (FREEZE, ANALYZE) e;
CHECKPOINT;
SELECT name,setting FROM pg_config WHERE name IN ('BINDIR','PKGLIBDIR');
SQL
done
date -u
echo READY
python3 plans.py own
bash phase.sh own 12
python3 inside.py own 12
stopall
start "$new" a
start "$old" b
python3 plans.py swap
bash phase.sh swap 12
python3 inside.py swap 12
python3 inside4.py swap 12
stopall
start "$old" a
start "$new" b
python3 plans.py own4
python3 inside4.py own 12
stopall
start "$old" a
start "$old" b
python3 plans.py aa
bash phase.sh aa 8
python3 inside.py aa 8
python3 inside4.py aa 8
python3 plans-diff.py
python3 stats.py
