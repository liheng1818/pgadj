set -eu
python3 mkprobe.py
cc -fPIC -shared -O2 -g -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare \
  -Ibuild -I../../include -isystem "$PG18_INCLUDE" build/{node,scan}.c \
  ../../src/storage/{page,pool,store,rxd,dense}.c ../../src/access/*.c -o build/pgadj.so
