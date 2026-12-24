set -eu
source ./env.sh
for m in "$@"; do
 taskset -c 0,1 bash pg.sh "$m" >"build/p$m.log" 2>&1 || { tail -30 "build/p$m.log"; exit 1; }
done
