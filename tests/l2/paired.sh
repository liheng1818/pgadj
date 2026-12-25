#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${L_LIB:?set L_LIB to the absolute path to the L shared object}"
: "${L2_LIB:?set L2_LIB to the absolute path to the L2 shared object}"
for name in L-a L2-a L2-b L-b;do
    case "$name" in
    L-*) export K_SMALL_LIB="$L_LIB";;
    L2-*) export K_SMALL_LIB="$L2_LIB";;
    esac
    FIELD_RUN=$name taskset -c 0,1 bash small.sh control 2>&1 | tee "results/$name.log"
    cp results/checksums-control.txt "results/checksums-$name.txt"
done
