# pgadj 0.8-G7 复现说明

本包包含 PostgreSQL 扩展、G6 基线源码、各阶段验收记录、初测与最终计时、计划、SQL、历史 Block 对照与结果摘要。SF1 原始输入和数据库安装文件需另行准备。先在解压根目录执行 `sha256sum -c SHA256SUMS`。指标见 `docs/G7.md`。

## 离线验算

在 `pgadj-g7/tests/g7` 下使用 Python 3、NumPy 和 Pandoc。verify.py 不需要运行数据库。它核对原始计时、结果摘要、资源、计划和搜索阶段计数，拒绝篡改样本并生成 CSV。report.py 会读取这些文件。以下命令会重新写入同名分析文件。

```bash
OPENBLAS_NUM_THREADS=1 python3 verify.py
python3 report.py /absolute/path/to/reports
```

- results/times.json 包含 12 轮预热、40 轮正式样本及各组 SQL。ic1.json 保存 160 轮独立复测。plans.json 和 counters.json 为计时结束后逐输入采集的执行计划和最后一次调用的计数器。stages.json 单独重放候选遍历。topo、repeat、long、confirm 的 JSON 分别保存纯遍历各轮的计时，参数和预期答案摘要在 tests/g1/results/work.json。
- inputs.csv 包含 88 个输入。routes.csv 的 24 行为 IC1、IC11 自然选路记录。repeat.csv 包含 IC1 各次复测。samples.csv 保存主测试客户端纳秒数。其他时间单位为毫秒。saved_pct 正数表示节省时间，topology.csv 的 change_pct 正数表示耗时增加。所有区间均为百分数。
- results/g7A 至 g7D 对应逐阶段验收。results/preD 保留调整未知数组估算之前的实验。历史 Block 记录存放在 tests/ldbcprops/results。重用的前提是数据清单、参数、查询含义及返回结果可比较。
- G7-engine.patch 基于 ee4ff18。G7 引擎提交为 f367517。PostgreSQL 安装时仍使用 0.8.0 扩展版本名。本轮在全新库上测试，不提供原地升级脚本。

## 重跑热测

需要独立 Linux 环境、CPU 0 和 1、PostgreSQL 18.7 头文件和服务端、pg_visibility、pg_checksums、C 编译器、psycopg2、NumPy 和 zstd。PG18_PREFIX 指向 Debian 布局的 usr 目录，PG18_INCLUDE 指向 PostgreSQL 18 server 头文件目录。SF1_DIR 指向包含 csv.zst 的 input 目录，上层还需相应的 validation.gz。脚本使用临时实例和本地回环地址的信任认证。请使用隔离环境和新的工作副本，保留原始结果供校验。

以下命令从源码根目录执行。可使用匹配摘要的已有输入跳过 prep.py。联机重跑保留既有四阶段和 preD 记录。若硬件配额、版本或输入不同，离线检验会有意拒绝与本次混用。

```bash
(cd tests/ldbcprops && source env.sh && python3 prep.py)
(cd tests/g1 && source env.sh && python3 prep.py)
export G4_INPUT="$PWD/tests/g1/build"
bash tests/g7/prepare.sh
bash tests/g7/run.sh 1 ic1 t0 t1
G7_REPEAT=1 bash tests/g7/run.sh t1
G7_REPEAT=2 bash tests/g7/run.sh t1
G7_REPEAT=3 bash tests/g7/run.sh t1 t0
bash tests/g7/regress.sh g7 g6 g5 g4 g3 g2 vm f1 f2 f3
(cd tests/g7 && OPENBLAS_NUM_THREADS=1 python3 verify.py)
```

只验收新增能力时，导出 PostgreSQL 环境变量后运行 `bash tests/run.sh g7`。所有 SF1 计时库均在磁盘上。F3-04 是独立合成的可见性图边界测试，正常重跑需要约 256 MiB 额外空间。本轮只对这项合成测试使用了临时内存表空间。G7 与 G6 同进程，G6 编译为独立符号绑定的动态库，仅重命名可见性图开关。归档包从 baseline.tar.gz 构建该库，仓库从 ee4ff18 构建。
