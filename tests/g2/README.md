# pgadj 0.8-G2 · 可选边属性内联

## 离线复核

在项目根目录运行 `OPENBLAS_NUM_THREADS=1 python3 tests/verify_g2.py`。需要 Python 3、NumPy 和启用的断言。脚本不联网，核对散列、数据库页面校验、各轮工作量、属性求和、VM 及 Heap 计数，重算汇总和区间。性能门槛未达标会保留在 targets.csv，脚本验证分类正确性。请在另一份副本中重跑测试，避免覆盖原始数据。

## 在独立实例重跑

需要 Linux、PostgreSQL 18（Debian 目录结构，包括服务器头文件、pg_visibility、pg_checksums）、cc、binutils、zstd、Python 3、psycopg2、NumPy。数据源沿用 [G1](../g1/README.md)，路径下放 Person、Tag、Place、Organisation 和五种关系对应的 .csv.zst，散列在 ../g1/ref/graph1.json。SF1 源文件未随包分发。主机应允许使用 CPU 0 和 1。脚本会创建一次性目录和实例，用本地实验认证，在回环地址或私有 Unix socket 使用端口 5981。只在隔离环境和普通 Linux 用户下使用，建议准备至少 700 MiB 空闲磁盘。所有测试串行运行。

```bash
export LAB_ROOT=/absolute/path/to/lab
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
cd tests/g2
source ../g1/env.sh
bash prepare.sh
bash run.sh 0 1
G2_TOPOLOGY=1 bash run.sh 0 1
cd ../..
for mode in g2 g2filter normal vm node rxd dense f1 f2 f3
do
    bash tests/run.sh "$mode" || exit 1
    cp "build/$mode.json" "build/checksums-$mode.txt" tests/g2/results/
done
cd tests/g2
OPENBLAS_NUM_THREADS=1 python3 analyze.py
OPENBLAS_NUM_THREADS=1 python3 sqlstats.py
python3 report.py
```

如使用 LAB_ROOT/v 虚拟环境，确保所需依赖在该环境可用。prepare.sh 先使用压缩包中的 base.tar.gz，或回到仓库 629a8c5 构建基线。初版实验在 results/initial，源码对应 fc04fa4，下载包另附 initial.tar.gz。该轮使用固定 2 KiB 的物理 RXD 槽上限。最终版按紧凑键的字节数决定晋升，实际槽位可到 3 KiB。只重跑最终版时保留初版存档。

pg.py 对同一份输入建两份等价的独立 Heap。紧凑版文件由本版写出，物理大小与 G1 完全一致，读取使用历史 G1 代码。两套动态库内的 C 符号通过 -Bsymbolic 各自绑定，并检查重定位表。每轮按固定随机顺序执行 25 个输入的 5 种模式，组内交替执行先后顺序。服务端循环不输出逐点结果，客户端时间包含同一统计接口的往返。单独的 topology.py 直接调用常规 BFS 入口，消费所有顶点后返回计数、ID 和与距离和，测量客户端耗时。对照三种扫描时轮换次序。g2filter.py 在未注入探针的普通构建上验证真实有选择性的 BFS。

Neo4j 参照保存在 ../g1/results/neo0.json 和 neo1.json。沿用相同起点、属性、输入与客户端协议记录，未新启 Neo4j。要重新采集请按 G1 的独立步骤执行。全量结果、区间及限制见 [G2 报告](../../docs/G2.md)。
