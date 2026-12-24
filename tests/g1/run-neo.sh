set -eu
source ./env.sh
for m in "$@";do taskset -c 0,1 bash neo.sh "$m" > "build/n$m.log" 2>&1 || { tail -40 "build/n$m.log";exit 1; };done
