#!/usr/bin/env bash
# Apply once to a dedicated upstream checkout. Never rewrite a local edit.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [[ $# != 2 || ! -f "$1/tests/mgbench/client.cpp" ]]; then
    echo "Usage: $0 MEMGRAPH_SOURCE_DIR --prepare-only|MEMGRAPH_CMAKE_BUILD_DIR" >&2
    exit 2
fi
tree=$(cd "$1" && pwd)
up="$tree/tests/mgbench"
if [[ $2 != --prepare-only ]]; then
    build=$(cd "$2" && pwd)
    grep -Fqx "CMAKE_HOME_DIRECTORY:INTERNAL=$tree" "$build/CMakeCache.txt" || {
        echo 'Configure this Memgraph checkout first (see README.md)' >&2
        exit 2
    }
fi

cd "$up"
manifests=("$here/mgbench.sha256" "$here/native.sha256")
if [[ -e pgadj.hpp ]]; then
    cmp pgadj.hpp "$here/pgadj.hpp"
    # Reconstruct the five pristine inputs in a scratch directory to verify
    # every byte, including lines outside the patch context.
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    while read -r hash path; do
        mkdir -p "$scratch/$(dirname "$path")"
        cp -- "$path" "$scratch/$path"
    done < <(cat "${manifests[@]}")
    (
        cd "$scratch"
        patch -Rs -p1 --fuzz=0 --force < "$here/pgadj.patch"
        sha256sum -c --quiet "${manifests[@]}"
    )
else
    sha256sum -c --quiet "${manifests[@]}"
    patch --dry-run --batch --forward -p1 --fuzz=0 < "$here/pgadj.patch" >/dev/null
    patch --batch --forward -p1 --fuzz=0 < "$here/pgadj.patch"
    cp "$here/pgadj.hpp" .
fi
grep '  ./workloads/' "$here/mgbench.sha256" | sha256sum -c --quiet
echo "mgbench $(cat "$here/UPSTREAM") + pgadj ready in $up"
if [[ $2 != --prepare-only ]]; then
    cmake --build "$build" --target memgraph__mgbench__client
    "$build/tests/mgbench/client" --version
fi
