#!/usr/bin/env bash
# Disposable benchmarks. Use a separate copy to keep the archived results.
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
test ! -e build/neo1 || { echo 'Use a clean experiment copy.';exit 1; }
python3 prep.py
taskset -c 0,1 bash import.sh 1
taskset -c 0,1 bash neo.sh 1
python3 layout.py
bash ../../tests/build.sh normal
taskset -c 0,1 bash pg.sh 1
PG_PAIRED=1 taskset -c 0,1 bash pg.sh 1
OPENBLAS_NUM_THREADS=1 python3 analyze.py
OPENBLAS_NUM_THREADS=1 python3 paired_analysis.py
