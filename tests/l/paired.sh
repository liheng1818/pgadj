#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${K_BASE:?set K_BASE to a K source checkout}"
: "${K_LIB:?set K_LIB to the K shared object}"
: "${L_LIB:?set L_LIB to the L shared object}"
for r in "${@:-L1}";do
   case "$r" in
   K*) export L_EXTENSION_ROOT="$K_BASE" K_SMALL_LIB="$K_LIB";;
   L*) export L_EXTENSION_ROOT=../.. K_SMALL_LIB="$L_LIB";;
   *) exit 2;;
   esac
   L_RUN="$r" taskset -c 0,1 bash small.sh recycle 2>&1|tee "results/$r.log"
   cp results/checksums-recycle.txt "results/checksums-$r.txt"
done
