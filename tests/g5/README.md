# pgadj 0.8-G5 复现说明

源码根目录下的 docs/G5-tid.md 是本次报告。扩展仍为实验版 0.8.0。用新的独立 PostgreSQL 18 实例加载。原有 G4 数据库不会自动注册 bfs_text。本文仅覆盖冻结图只读路径。

## 离线复算

在解压根目录执行 sha256sum -c SHA256SUMS，然后进入 pgadj-g5/tests/g5。需要 Python 3 与 NumPy，重建网页另需 pandoc。

```bash
OPENBLAS_NUM_THREADS=1 python3 verify.py
python3 report.py /absolute/path/to/new-reports
```

results/times.json 包含所有姓名测试的原始时间、结果摘要、实际 SQL 和配置。results/counters.json 与 plans.json 为计时后的执行统计。topo0、topo1 和 extra-g2 分别为两次完整拓扑回归及独立的 G2 追加试验。样本中计时单位为纳秒，汇总和输入表为毫秒。结果 CSV 中的 g4 和 b 分别表示旧、新版本只计算拓扑，g4pk 和 pk 从主键查姓名，direct 和 batch 使用新函数。raw 前缀表示返回完整姓名。analysis.json 中的 scaled_to_historical 仅是按比例折算。

## 联机重跑

使用独立副本。需要 Linux、编译器、Python 3、psycopg2、NumPy、zstd、PostgreSQL 18.7 服务端与开发头文件，以及与原实验一致的 SF1 原始输入。PG18_PREFIX 对应 Debian 目录结构的 usr 目录，PG18_INCLUDE 指向 server 头文件，包含 pg_visibility。SF1_DIR 指向解压准备好的 input 目录，其中是按实体和关系命名的 csv.zst，上一层还有 validation.gz。原始大文件和数据库可执行文件不随包分发。CPU 0 和 1 需要可用。脚本使用临时私有数据库，在本机回环地址 5981 端口短时使用信任认证，只在隔离实验机上运行。

在源码根目录的全新副本中执行以下命令。保留已有的历史结果 JSON。若已有逐字节相同的 .v 和 .e，可直接放入对应 build 目录并跳过 prep.py。

```bash
(cd tests/ldbcprops && source env.sh && python3 prep.py)
(cd tests/g1 && source env.sh && python3 prep.py)
export G4_INPUT="$PWD/tests/g1/build"
(cd tests/g5 && source ../ldbcprops/env.sh && bash prepare.sh && \
 taskset -c 0,1 bash pg.sh 1 && taskset -c 0,1 bash pg.sh t0 && \
 taskset -c 0,1 bash pg.sh t1 && G5_EXTRA_G2=1 taskset -c 0,1 bash pg.sh t0)
bash tests/g5/regress.sh g5 g4 g3 g2 vm f1 f2 f3
(cd tests/g5 && OPENBLAS_NUM_THREADS=1 python3 verify.py)
```

源码包里的 tests/g5/baseline.tar.gz 只包含旧库构建所需的 src 与 include。仓库内可从提交 9376a29 获取。首次运行建议使用空的 build 子目录。基准运行结束后执行器会删除自己的临时实例，保留测量结果。F3 回归的最后一个 VM 边界夹具需要额外磁盘空间，本次仅该独立合成夹具使用了临时内存表空间。运行 tests/run.sh g5 即可单独检查新路径，需先导出相同的 PostgreSQL 环境变量。原始历史 Neo4j 只作为复算输入。
