# 0.9-G 可复现的 SF1 单客户端热测

此目录通过本地客户端提交 Cypher。服务端使用 C 解析器、图计划和原生图索引。客户端测试代码依赖 Python 3.12、psycopg2 和 neo4j 驱动。数据为已校验的 SF1 静态基图，测试不产生 LDBC 官方分数。

## 离线审核

在仓库根目录执行以下命令。只需 Python 标准库。程序校验结果摘要、模板、输入顺序、实际执行计划和每次写入的返回值及计数，再生成逐项 CSV、每组参数的中位数和汇总文件。

```bash
python3 tests/native09/sf1/report.py
```

- [逐项 CSV](results/per-query.csv) 中负百分比代表 0.9 用时更少。读查询分别计算 5 组参数的 7 轮中位数，再取算术平均。每条写模板取每轮首次出现的计时，按 7 轮取中位数。类别取各查询的算术平均。
- `*-reads.json.gz` 的每条样本顺序为查询名、从零开始的参数序号、耗时纳秒、规范化结果 SHA-256、返回行数。每轮 165 个样本。比较使用 [check.py](../../i/check.py) 中已有的顺序与集合规范化规则。
- `*-writes.json.gz` 的每条样本顺序为步骤、点变更数、边变更数、耗时纳秒、Cypher SHA-256、返回计数、从零开始的轮号。U7r 是 U7 的第二种入参。第 1 至 3 轮预热，第 4 至 10 轮正式计时，完整 26 步的耗时含重复操作。16 项单独的中位数不能相加得到一次完整业务序列的耗时。
- `*-plans.json.gz` 均在计时后单独采集。三个 PostgreSQL 读入口各有 165 个 EXPLAIN ANALYZE 计划。Block 每条查询用第一组参数取一次 EXPLAIN，只看选路，共 33 个估算计划。
- `legacy09` 是同一份 0.9 构建在统一入口测试之后，用六参数读入口进行的附加实验。它与 `l5` 是两个独立的对照。

- `summary.json` 中的 `faster_pg09` 表示 0.9 查询均值低于该基线的模板数量，未设显著性门槛。`geomean_pg09_over_baseline` 是各模板用时比的几何均值，低于 1 意味着 0.9 按此口径更快。`rounds165` 保留每轮全部查询的计时之和，可检查离散程度和长尾。

## 在线复测

要求本机允许使用 CPU 0、1。依赖 PostgreSQL 18.7 及开发头、Neo4j Community 2026.11.0 Block、JDK 21、C/C++ 编译器、zstd 和 gzip。使用完整 Git 历史和三个独立的空目录，顺序运行。每套库保留在自己的实验目录内。按实测容量，保留三套库需要预留超过 10 GiB 的磁盘。若只保留一套，在确认停库和保存结果后可回收私有实验实例。不要将正式实例指向这些目录。Neo4j 仅监听本机 Bolt 7764，实验配置关闭认证。

将下列路径改为实验主机上的绝对路径。LAB_ROOT 下的 v/bin 提供测试驱动，libs 可以提供本地共享库。PG18_PREFIX 指向带 lib/postgresql/18 和 share/postgresql/18 的干净安装树。SF1_DIR 包含 [清单](../../i/manifest.json) 中 31 份对应的 csv.zst 文件，数据文件随用户实验环境提供。

```bash
export LAB_ROOT=/path/to/lab
export PATH="$LAB_ROOT/v/bin:$PATH"
export SF1_DIR="$LAB_ROOT/sf1ro/input"
export PG18_PREFIX="$LAB_ROOT/pgcore/dist/usr"
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
export NEO4J_HOME="$LAB_ROOT/neo4j-community-2026.11.0"
suite="$PWD/tests/native09/sf1"
dir=$(mktemp -d "$LAB_ROOT/sf1-XXXXXXXX")
mkdir "$dir"/{pg09,l5,block}
(cd "$dir/pg09" && bash "$suite/run_pg.sh" pg09)
(cd "$dir/l5" && bash "$suite/run_pg.sh" l5)
(cd "$dir/block" && bash "$suite/run_block.sh")
python3 "$suite/report.py" "$dir/pg09/tests/l5/results" \
  "$dir/l5/tests/l5/results" "$dir/block/tests/k/results"
```

最后一个命令会将测量结果写到本工作副本的 results 下，复测请使用独立副本。测试从 Git HEAD 取 0.9 源码，从 e76f214 取 L5 源码。PostgreSQL 使用私有 Unix socket，建库时可以使用临时内存排序空间。活跃 Heap、索引、WAL 和 Neo4j Block 数据文件均位于磁盘。读测禁用 PostgreSQL 临时表空间。三库使用相同的读查询顺序和静态数据。Block 在预检查前建立 `Message(creationDate,id)` 和 `HAS_MEMBER(joinDate)` RANGE 索引，检查 ONLINE 后开始预热。两种 PostgreSQL 构建有对应的消息时间和入会时间局部索引。各引擎自主选路。

## 需要区分的接口和数据语义

1. 0.9 读写全走 `pgadj.cypher`，使用 JSONB 参数。L5 读取用 `cypher_native`，G1–G5 按 J6 原有三参 GraphExpand 接口运行，其余用六参入口。G9 仅在 L5 用等价的 `EXISTS((u)-[:KNOWS]-(v))` 模式谓词。其他读查询沿用[仓库固定模板](../../h/queries)，各库写入均用[同一套原文](../../l3/queries)。L5 写入使用 `cypher_write`。
2. 原始输入的 HAS_MEMBER 使用 joinDate。Interactive v2 的 U5 使用 creationDate。两种接口预期不同，PostgreSQL 每种边只映射一个 bigint 列。两套查询分阶段运行，在边界通过新注册的模型切换时间戳字段名称，未重写 Cypher。写入只操作测试序列中的新成员关系。此项不验证两个键在同一时刻共存。
3. 读计时为客户端发起执行到结果取完，PostgreSQL 使用预编译语句，Neo4j 使用 Bolt。写入使用自动提交。两种 PostgreSQL 入口在计时之外读取本后端刷新后的表统计，核对各表插入数减删除数的变化，并检查双向邻接及业务属性。Neo4j 检查驱动返回的更新统计和图状态。所有样本保留。
4. IS2、IS7 和 IC1 使用仓库已有的适配模板，见 [模板来源](../../h/README.md)。查询参数来自 [cases.json](../../i/cases.json)。`results/cases.json` 保存实测时延，与参数文件分开。
5. 每次复测需要保证独占实验库、充足的本地磁盘和相同资源配额。历史结果只用作答案校验。时延涉及驱动、查询规划、属性访问与执行，不能把差距全部归于存储布局。
