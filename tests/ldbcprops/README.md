# 真实属性投影与 LDBC 查询对照

引擎来自 pgadj 0.8-G4 的 484952d，使用普通构建和公开 SQL 函数。实验目录为 tests/ldbcprops。研究问题是查询自然请求属性时的端到端成本。观察原始投影、等价 VID 查询和存储布局。无强制回表、无清缓存、无人工填充或截短属性。关系表的 property_value 按 type_id 分别保存创建时间、入职年或毕业年。关系属性投影限制为一个 bigint 类型。普通 SQL 查询中的顶点表 join 计入整条查询时间。

## 离线复算

在此目录使用 Python 3 和 NumPy。原始数据不需数据库权限。

```bash
export OPENBLAS_NUM_THREADS=1
python3 verify.py
python3 report.py /absolute/path/to/output
```

报告生成另需 pandoc。ZIP 根目录的 SHA256SUMS 可用 sha256sum -c 校验。results 目录保留逐查询原始计时、预期摘要和参数、执行计划、计数器以及汇总 CSV。neo-plans.json 来自同一实例停库后重启再预热的独立 PROFILE。计时结束后的第一遍计划导出未处理无子项的叶算子，已修正，原始计时完整保留。复现脚本会直接在计时后采集计划。

## 联机复测

请将源码解压到独立目录，复测会刷新结果。需要至少 1 GiB 空间，Linux CPU 0 和 1、PostgreSQL 18.7 Debian 目录结构和服务端头文件、pg_visibility、pg_checksums、编译器、JDK 21、Neo4j Community 2026.11.0、zstd、Python 的 neo4j 和 psycopg2 驱动。数据库端口 5981 和 7764 只监听回环，使用实验认证。非 root 运行，保持冻结图，计时期间单库运行。

```bash
export LAB_ROOT=/absolute/path/to/lab
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/ldbc/input
export NEO4J_HOME=/absolute/path/to/neo4j
bash run.sh
```

源数据为旧版 LDBC SNB SF1 的竖线分隔 CSV，文件名和 SHA-256 在 results/input.json。SF1_DIR 的上一级需要同源验证流 validation.gz。prep.py 对四个查询分别取首次出现、人物在静态快照中存在且不重复的参数，IS1、IS3 和 IC11 各 16 个，IC1 取 8 个。Neo4j 的查询来自 ref，保留许可证和版权声明。neo.py 将 IC1 的两处 CASE 值比较空值改为 IS NULL 以正确处理空列表。用原 CSV 的独立 Python 实现核验每条结果，排序和属性全部比对，两个无序的组织列表排序后比较。报告中的均值先对每个参数取 16 轮中位数，再等权取平均。相邻两轮成块重采样 4,000 次，库内同轮配对，跨库分别抽样。

## 数据字典

- comparison.csv 为第一轮相同参数跨库对比，pg_div_neo 小于 1 表示 pgadj 更快。summary.csv 附合并请求 P50、P95 和分半结果。
- effects.csv 中每行的 base 与 query 为实际比较的投影。cases.json 同时保留实际参数、每条预期结果的 SHA-256 和投影聚合值。
- pair-effects.csv 是独立的 PostgreSQL 复测。rewrite 为等价 SQL 对照，projection 为点查路径的投影增量。T、E、B、BH 的语句完全相同，在同一组中只执行一次。q 为第一种关系连接，alt 为明确单个 VID 至多匹配一个顶点的横向子查询。两种写法均未修改索引、统计或规划器参数。IC11 还会先缩减候选再投影。
- 诊断中 T、V、E、VE 分别为一跳计数、姓名字符数和、好友时间和、两者之和同时返回。B、BH、BN 为两跳去重后计数、创建时间和、姓名字符数和。W、WE 是 IC11 中按国家查找工作边的分支，分别只计数和额外返回工作年份和。
- profiles.csv 里图扫描计数不含普通 SQL 连接的取行。多次调用时 last_scan 只保留最后一次，因此多调用执行计划的整条图扫描计数留空。WE 单独核验每个公司的实际工作关系年和与自然回表数。pair-plans.csv 给出顺序扫描、按 VID 主键查找、图函数执行次数和命中计数。profile 不计入主测。不可将 DB Hits、页命中与物理读或回表一一对应。
