#!/usr/bin/env bash
# Run in a disposable copy with K_SMALL_LIB pointing to the module under test.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p results
tests=(smoke layers mvcc fault snapshot fields coverage mixed wide granular rebind retained
       dense cascade batch deep hub durable writes parallel local reclaim scopes spans
       recycle5 semantic bulk5 tck5 guards)
for test in "${tests[@]}"; do
    bash small.sh "$test" |tee "results/$test.log"
    grep -q 'Bad checksums:  0' "results/checksums-$test.txt"
done
