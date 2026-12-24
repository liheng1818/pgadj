export LAB_ROOT=${LAB_ROOT:-$(realpath ../../..)}
export PG18_PREFIX=${PG18_PREFIX:-$LAB_ROOT/pgcore/dist/usr}
export PG18_INCLUDE=${PG18_INCLUDE:-$PG18_PREFIX/include/postgresql/18/server}
export LD_LIBRARY_PATH="$LAB_ROOT/libs/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PATH="$LAB_ROOT/v/bin:$PATH" LC_ALL=C.UTF-8
export SF1_DIR=${SF1_DIR:-$LAB_ROOT/sf1ro/input}
export NEO4J_HOME=${NEO4J_HOME:-$LAB_ROOT/neo}
mkdir -p build results
