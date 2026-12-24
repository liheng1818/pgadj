#!/usr/bin/env bash
# Read-only syntax diagnostics. No AGE catalogs, planner, or runtime required.
set -euo pipefail
cd "$(dirname "$0")"
source ../ldbcprops/env.sh
sha256sum -c age.sha256
if ! command -v bison >/dev/null && test -x "$LAB_ROOT/parser44/bin/usr/bin/bison";then
    export PATH="$LAB_ROOT/parser44/bin/usr/bin:$PATH"
    export BISON_PKGDATADIR="$LAB_ROOT/parser44/bin/usr/share/bison"
    export M4="$LAB_ROOT/parser44/bin/usr/bin/m4"
fi
PGHOST=$(mktemp -d "$PWD/build/syntax-XXXXXX")
export PGHOST
export PGPORT=5925 PGDATABASE=postgres PGDATA="$PGHOST/data"
unset PGUSER PGSERVICE PGPASSWORD PGHOSTADDR PGOPTIONS
bin="$PG18_PREFIX/lib/postgresql/18/bin"
cleanup(){
    if test -f "$PGDATA/postmaster.pid"; then "$bin/pg_ctl" -D "$PGDATA" -w stop -m fast || return 1;fi
    if [[ "$PGHOST" == "$PWD"/build/syntax-?????? && ! -e "$PGDATA/postmaster.pid" ]];then rm -rf -- "$PGHOST";fi
}
trap cleanup EXIT
cp -r age "$PGHOST/stock"
(
    cd "$PGHOST/stock"
    cp stock/cypher_gram.y src/backend/
    flex -o src/backend/ag_scanner.c src/backend/ag_scanner.l
    bison -o src/backend/cypher_gram.c --defines=src/include/parser/cypher_gram_def.h src/backend/cypher_gram.y
    cc -O1 -fPIC -shared -Wl,-Bsymbolic -I"$PG18_INCLUDE" -Isrc/include -Isrc/include/parser \
        src/backend/{ag_scanner,cypher_gram,cypher_keywords,cypher_parser,bridge}.c -o "$PGHOST/stock.so"
)
"$bin/initdb" --wal-segsize=1 --no-locale --encoding=UTF8 -A trust -D "$PGDATA" >build/stock.log
"$bin/pg_ctl" -D "$PGDATA" -o "-c listen_addresses='' -k $PGHOST -p $PGPORT" -w -l "$PWD/build/stock-server.log" start
python3 -B -u age_stock.py
AGE_PRIVATE_CLUSTER=1 python3 -B -u age_probe.py
