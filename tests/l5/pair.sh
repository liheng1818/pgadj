#!/usr/bin/env bash
# Run in a disposable test directory after SF1 base load and before pg24.py load.
# Keep the compressed snapshot offline; both measured clusters run on disk.
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
: "${L4_SO:?path to the verified L4 binary}"
bin=build/usr/lib/postgresql/18/bin
lib=build/usr/lib/postgresql/18/lib/pgadj.so
data="$PWD/build/data"
[[ -d $data && ! -L $data && ! -e build/pair.path && -f $data/postmaster.pid ]]
bash build/cluster.sh - <<'PY'
from load_core import connect
db,c=connect()
c.execute("select pg_relation_size(vi),(select count(*) from pgadj.slot_history),(select count(*) from pgadj.retired_leaf),(select count(*) from pgadj.retired_aux) from pgadj.registry where name='sfadj'")
assert c.fetchone()==(8192,0,0,0)
db.close()
PY
bash build/cluster.sh stop
test -f results/checksums.txt
cp results/checksums.txt results/pristine.txt
tmp=$(mktemp -d /dev/shm/pgadj-offline-XXXXXX)
echo "$tmp" >build/pair.path
tar -C "$data" -cf - . |zstd -q -1 -o "$tmp/seed.zst"
zstd -tq "$tmp/seed.zst"
sha256sum "$tmp/seed.zst" |cut -c1-64 >results/seed.sha256
# Independent restores of the identical, never-written index. Never
# install the old library over a database with L5 locator or page history.
files=(pg24.json pg24.log pg-mixed.json pg-mixed.log pg-insert.json pg-ldbc.json pg-write.log prepared.json complex.json complex.log post.log checksums.txt)
mkdir -p results/mirror/main
for phase in control primary repeat5 repeat4; do
    case "$phase" in control|repeat4) v=L4;; *) v=L5;; esac
    [[ -f $data/PG_VERSION && ! -f $data/postmaster.pid && ! -L $data ]]
    test "$(cat "$data/PG_VERSION")" = 18
    if [[ $v == L4 ]];then
        export K_RECHECK_LIB="$L4_SO"
    else
        export K_RECHECK_LIB=../../build/pgadj.so
        grep -q 'Bad checksums:  0' results/control/checksums.txt
    fi
    test "$(sha256sum "$K_RECHECK_LIB" |cut -c1-64)" = "$(python3 -c "import json;print(json.load(open('results/versions.json'))['${v}_so'])")"
    test "$(sha256sum "$tmp/seed.zst" |cut -c1-64)" = "$(cat results/seed.sha256)"
    # Retire only the just-verified private cluster, keeping its sort tablespace link external.
    find "$data" -mindepth 1 -delete
    zstd -qdc "$tmp/seed.zst" |tar -C "$data" -xf -
    test ! -L "$lib" && test "$(stat -c %h "$lib")" = 1
    cp "$K_RECHECK_LIB" "$lib"
    taskset -c 0,1 "$bin/pg_ctl" -w -D "$data" -l "$PWD/build/server.log" start
    echo "BEGIN $v"
    bash build/cluster.sh pg24.py load
    bash build/cluster.sh restart
    bash build/cluster.sh pg24.py run |tee results/pg24.log
    bash build/cluster.sh mixed.py pg |tee results/pg-mixed.log
    bash build/cluster.sh restart
    bash build/cluster.sh post.py |tee results/post.log
    bash build/cluster.sh ../l3/insert.py pg
    bash build/cluster.sh bench_write.py pg 10 |tee results/pg-write.log
    bash build/cluster.sh cycon.py |tee results/complex.log
    if [[ $phase == primary ]];then
        bash build/cluster.sh bench_write.py pg 1 plan
        bash build/cluster.sh isolate.py |tee results/isolate.log
    fi
    bash build/cluster.sh stop
    case "$phase" in
        control) dest=results/control ;;
        primary) dest=results/mirror/main ;;
        *) dest=results/mirror/$v ;;
    esac
    mkdir -p "$dest"
    for f in "${files[@]}";do cp "results/$f" "$dest/";done
    cp results/{storage.json,source.log} "$dest/"
    echo "END $v"
done
for f in "${files[@]}";do cp "results/mirror/main/$f" results/;done
unlink "$tmp/seed.zst"
rmdir "$tmp"
mv build/pair.path build/pair.done
