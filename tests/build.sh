#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
inc=${PG18_INCLUDE:-"$(pg_config --includedir-server)"}
mkdir -p build
flags=()
if [[ ${1:-lab} != normal ]];then flags+=(-DPGADJ_TEST);fi
# Keep the AGE-derived lexer, generated grammar and AST symbols private to pgadj.
cyflags=(-fPIC -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare
         -fvisibility=hidden -Iinclude -Isrc/cypher/include -Isrc/cypher/generated -Isrc/cypher/generated/parser -isystem "$inc")
objects=()
for f in src/cypher/*.c src/cypher/generated/*.c; do
    obj=build/"$(basename "$f" .c)".o
    cc "${cyflags[@]}" -c "$f" -o "$obj"
    objects+=("$obj")
done
cc -fPIC -shared -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare "${flags[@]}" -Iinclude -isystem "$inc" src/storage/*.c src/access/*.c "${objects[@]}" -o build/pgadj.so
