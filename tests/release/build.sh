#!/usr/bin/env bash
# Check PGXS in isolation, without writing to the PostgreSQL installation.
set -euo pipefail
cd "$(dirname "$0")/../.."
config=$(command -v "${PG_CONFIG:-pg_config}")
[[ $("$config" --version) == "PostgreSQL 18."* ]]
mkdir -p build
work=$(mktemp -d "$PWD/build/release-XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work"/{srcdir/sql,bin,stage}
cp -R Makefile pgadj.control src include "$work/srcdir/"
cp sql/pgadj--*.sql "$work/srcdir/sql/"
cd "$work/srcdir"

# A Python invocation is a regression even if the build ignores its exit code.
export PYTHON_PROBE="$work/python-invoked"
cat > "$work/bin/python3" <<'SH'
#!/bin/sh
touch "$PYTHON_PROBE"
exit 1
SH
chmod +x "$work/bin/python3"
ln -s python3 "$work/bin/python"
export PATH="$work/bin:$PATH" PG_CONFIG="$config"
unset PGADJ_CORE_ONLY
make -s clean
make -s
test ! -e sql/pgadj_cypher--0.8.0.sql
# Even an old, untracked generated SQL file must never be auto-installed.
touch sql/pgadj_cypher--0.8.0.sql pgadj_cypher.control
make -s install DESTDIR="$work/stage"
ext="$work/stage$("$config" --sharedir)/extension"
lib="$work/stage$("$config" --pkglibdir)"
cmp pgadj.control "$ext/pgadj.control"
cmp sql/pgadj--0.9.0.sql "$ext/pgadj--0.9.0.sql"
test -s "$lib/pgadj.so"
test ! -e "$PYTHON_PROBE"
test -z "$(find "$work/stage" \( -name 'pgadj_cypher*' -o -name '*.py' \) -print -quit)"
echo 'PASS core-only PGXS build and staged install without Python'
