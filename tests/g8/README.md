# pgadj 0.8-G8 复现说明

实验目标与结果见 [G8 报告](../../docs/G8.md)。压缩包包含 G8 PostgreSQL 扩展、相对 G7 的源码补丁、G7 基线、逐轮数据、计划、验收记录及历史 Block 记录。SF1 原始 CSV、数据库安装程序与现成数据目录不在包内。仓库内的完整报告位于源码根目录下的 `docs/G8.md`。

## 离线核验

先在解压目录运行 `sha256sum -c SHA256SUMS`。进入 `pgadj-g8/tests/g8`，使用 Python 3.11 以上、NumPy 和 Pandoc。不要设置 PYTHONOPTIMIZE。这一步无需数据库，会重写本地 CSV 和 validation.json。

```bash
OPENBLAS_NUM_THREADS=1 python3 verify.py
python3 report.py /absolute/path/to/reports
```

verify.py 核对固定归档，包括 G7 的 SQL、结果摘要、两库图清单、主机配额、每轮顺序、计划、计数、空间和阶段快照，另作 8 类负例。report.py 的正文是本次实验结论，表格从归档生成。请保留原件，在单独副本上重测。不同资源、输入和版本不应与原记录混用。

## 结果文件

- `results/business.json` 是 G7 和 G8 的 88 输入主测。`props.json` 在同一 G8 代码上比较指定与省略附加列。`confirm.json` 是 56 输入复测。
- `t0/t1` 是 KNOWS / 混合图上的原聚合。`rt0/rt1` 为和历史 Block 对应的计数。`check0/check1` 只重测原聚合的 G1，`multi0/multi1` 再轮换 8 对后端。每个 JSON 包含全部热身和正式轮次、SQL 和建库信息。观测数组依次为查询、从 0 开始的参数编号、版本、客户端纳秒数和参考结果摘要。拓扑先验算全部可达顶点和距离，计时轮校验返回的聚合并记录对应的参考摘要。
- 同名前缀的 `-plans.json` 为独立重放。`results/block` 和 `tests/ldbcprops/results/neo*.json` 为历史数据。`accept-A/B/C` 是递增验收，`phaseA/B/C` 是阶段建库和遍历记录。最终回归在 `g8.json`，加上两组跨阶段测试。`phase.sh` 供对应历史提交使用，请勿拿最终版本覆盖中间快照。
- `summary.csv` 为按查询的汇总与区间。`inputs.csv` 是逐输入中位数，`counters.csv` 是算子计数，`storage.csv` 含物理大小和构建时间。毫秒计时，MiB 空间，saved_pct 为正表示耗时降低，序号从 1 开始。

## 构建与热测

需要隔离 Linux 环境，CPU 0、1，内存配额 8 GiB，独立的 Debian 布局 PostgreSQL 18.7 安装（含服务端头文件、pg_visibility、pg_checksums）、C 编译器、psycopg2、NumPy 与 zstd。以非 root 用户运行。脚本在临时目录初始化信任本地回环连接的 PostgreSQL 实例，保留足够临时磁盘空间。不要用于生产库。新版本继续使用实验扩展号 0.8.0，使用全新数据库，不提供原位迁移。

从源码根目录执行。PG18_PREFIX 指向安装树的 usr，PG18_INCLUDE 指向 PostgreSQL 18 server 头文件目录。SF1_DIR 内应含对应的 csv.zst，其父目录有 validation.gz。可以复用通过 SHA256 摘要校验的中间输入，省略两次 prep.py。

```bash
export PG18_PREFIX=/absolute/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
export SF1_DIR=/absolute/path/to/sf1/input
(cd tests/ldbcprops && source env.sh && python3 prep.py)
(cd tests/g1 && source env.sh && python3 prep.py)
export G4_INPUT="$PWD/tests/g1/build"
bash tests/g8/prepare.sh
bash tests/g8/run.sh business props t0 t1 rt0 rt1 check0 check1 confirm multi0 multi1
bash tests/g8/regress.sh g8 g7 g6 g5 g4 g3 g2 vm f1 f2 f3
(cd tests/g8 && OPENBLAS_NUM_THREADS=1 python3 verify.py)
```

只跑新增验收可以在设置 PG 变量后执行 `bash tests/run.sh g8`。F3 合成边界回归正常需要约 256 MiB 额外磁盘。本轮仅在该合成用例中使用临时内存表空间。所有 SF1 计时均为磁盘持久化实例。prepare.sh 在源码仓库从 `9826e2a` 取基线，在压缩包中解开 `tests/g8/baseline.tar.gz`。G7 动态库在私有目录使用 pgadj7 名称，安装在独立数据库。基线不加载 G8 的实验布局或新增列。

## 开启新布局

使用 `SET pgadj.dense_layout = 'direct'` 再创建或重建图索引。NODE 新附加列参数限定为一个 bigint 与两个文本列。可参考 `bench.py` 中的建库 SQL。默认 classic，不指定附加列时不启用新尾部内联。只支持冻结图，图索引存在期间源表写入受限。
