# pgadj 0.8-G6 复现说明

## 离线复算

源码包包含业务查询和两个专项的全部正式与预热记录、计时后的执行计划、逐个阶段的计数器、G5 基线代码，以及已复核的 Neo4j Block 原始结果。数据库安装文件与 SF1 原始大文件不在包内。在解压根目录运行 sha256sum -c SHA256SUMS 校验，然后进入 pgadj-g6/tests/g6。需要 Python 3、NumPy，重建网页还需 pandoc。

```bash
OPENBLAS_NUM_THREADS=1 python3 verify.py
python3 report.py /absolute/path/to/new-reports
```

results/times.json 保存各臂 SQL、原始计时和输出摘要。plans.json 和 counters.json 按查询、执行臂、输入编号排列。stages.json 在计时外独立重放 IC1 与 IC11 的各个子查询。read-only 业务计时中不读取计数器。preD 目录为引入单列数值投影前的初测。results/inputs.csv 用负号表示 G6 耗时降低，summary.csv 与 effects.csv 用正数表示节省百分比。topology.csv 和 repeat.csv 正数表示变慢。samples.csv 是 PG 正式轮次的纳秒数据，其他汇总时间单位为毫秒。业务查询的直接、批量对照均只影响新接口所投影的顶点列。显式 batch 仍允许因单层太小或空间不足而逐行处理。

## 联机重跑

使用全新副本。实验需要 Linux、CPU 0 和 1、支持 PostgreSQL 18 的编译器、Python 3、psycopg2、NumPy、zstd、PostgreSQL 18.7 服务端与头文件、pg_visibility 和 pg_checksums。导出 PG18_PREFIX 指向 Debian 风格的 usr 目录，PG18_INCLUDE 指向 server 头文件目录，SF1_DIR 指向含 csv.zst 的 input 目录，其父目录还需有相应 validation.gz。使用独立机器，测试在回环地址 5981 端口启用信任认证，结束后删除脚本自己的临时实例。重跑会覆盖同名实验结果。

在源码根目录执行以下命令。已有匹配 SHA-256 的输入时可跳过相应的 prep.py。历史 Neo4j Block 的结果仅在图文件清单、参数、输出摘要和查询语义一致时适用。PG 复测用本地旧版库与新版库在同一后端交错执行，旧代码仅重命名 VM 参数、单独绑定动态符号。仓库内基于提交 5e99054，压缩包内使用 baseline.tar.gz。

```bash
(cd tests/ldbcprops && source env.sh && python3 prep.py)
(cd tests/g1 && source env.sh && python3 prep.py)
export G4_INPUT="$PWD/tests/g1/build"
bash tests/g6/prepare.sh
bash tests/g6/run.sh 1 t0 t1
G6_REPEAT=1 bash tests/g6/run.sh t0 t1
bash tests/g6/regress.sh g6 g5 g4 g3 g2 vm f1 f2 f3
(cd tests/g6 && OPENBLAS_NUM_THREADS=1 python3 verify.py)
```

所有 SF1 计时实例都在普通磁盘目录。F3 回归的合成 VM 边界夹具需要额外磁盘空间。本次仅这一独立验收用例使用内存临时表空间。只运行 G6 新功能可在导出 PostgreSQL 环境变量后使用 bash tests/run.sh g6。阶段 A 到 D 的初始记录在 results/g6A 至 g6D 中。verify.py 会验证每个阶段的新增用例并拒绝故意破坏的样本。所有自动分支、SQL 及参数可在 queries.py 和 results/times.json 查看。
