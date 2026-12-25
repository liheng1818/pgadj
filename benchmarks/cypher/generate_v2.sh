#!/usr/bin/env bash
# Generate an internally matched set. Never substitute a v1 archive for v2.
set -euo pipefail
sf=${1:?usage: generate_v2.sh 1|10|100 DATA_DIRECTORY}
case "$sf" in 1|10|100) ;; *) echo "Expected 1, 10 or 100" >&2; exit 2 ;; esac
mkdir -p "${2:?missing data directory}"
dest=$(realpath "$2")
raw=$dest/bi-sf$sf-raw
csv=$dest/bi-sf$sf-composite-merged-fk
factors=$dest/factors-sf$sf
for path in "$raw" "$csv" "$factors"; do
  if [[ -e $path || -L $path ]]; then echo "Use a clean directory, found $path" >&2; exit 1; fi
done
stage=$(mktemp -d "$dest/.generate-$sf-XXXXXXXX")
mkdir "$stage"/{raw,csv}
datagen() {
  docker run --rm --volume "$stage/$1:/out" ldbc/datagen-standalone:0.5.1-2.12_spark3.2 \
    --cores "${DATAGEN_CORES:-$(nproc)}" --parallelism "${DATAGEN_PARALLELISM:-$(nproc)}" \
    --memory "${DATAGEN_MEMORY:-8G}" -- --mode bi --scale-factor "$sf" "${@:2}"
}
datagen raw --format parquet --generate-factors
datagen csv --format csv --format-options compression=gzip
test -d "$stage/raw/graphs/parquet/raw/composite-merged-fk/dynamic/Person"
test -d "$stage/raw/factors/parquet/raw/composite-merged-fk/people4Hops"
test -d "$stage/csv/graphs/csv/bi/composite-merged-fk/initial_snapshot/dynamic/Person"
mv "$stage/raw" "$raw"
mv "$stage/csv" "$csv"
ln -s "bi-sf$sf-raw/factors" "$factors"
rmdir "$stage"
