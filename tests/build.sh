#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
inc=${PG18_INCLUDE:-"$(pg_config --includedir-server)"}
mkdir -p build
flags=()
if [[ ${1:-lab} != normal ]];then flags+=(-DPGADJ_TEST);fi
cc -fPIC -shared -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare "${flags[@]}" -Iinclude -isystem "$inc" src/storage/*.c src/access/*.c -o build/pgadj.so
