# 在 pgadj 中运行上游 mgbench

固定版本为 [memgraph/memgraph d7762c2](https://github.com/memgraph/memgraph/tree/d7762c23bccc7445a37620373b706a6672580bf0/tests/mgbench)。构建会校验 38 个上游 Python 文件及 15 个附属文件。原版保存在构建目录的 `native/`，pgadj 的双库入口复用该版本的工作负载注册表、查询生成器和单线程校准逻辑。上游源码由构建脚本下载或从外部源码目录读取，无需在 pgadj 中维护副本。原版 PostgreSQL 客户端直接执行 SQL。pgadj 的图索引建立、pgadj.cypher 调用、两库输入对齐和校验由本项目提供。

只测点边增删改查见 [远端 CRUD 任务书](HOST_VALIDATION.md)。

## 构建与运行

按 [README](README.md) 安装 PG18、pgadj、Neo4j 5.26、JDK 和 Python 依赖。全文负载需要 PostgreSQL contrib 的 pg_trgm。以下命令从 pgadj 仓库根目录运行。只在隔离机器上使用，双库模式会初始化无密码回环实例。输出目录必须是新目录。

```bash
D="$PWD/benchmarks/cypher/mgbench"
WORK=$(mktemp -d)
export PG_BIN=/opt/pgsql18/bin NEO_DIST=/opt/neo4j-community-5.26.12
export MGBENCH="$WORK/mgbench"
python3 -m venv "$WORK/venv"
source "$WORK/venv/bin/activate"
python3 -m pip install -r "$D/requirements.txt"
bash "$D/build.sh" --fetch "$MGBENCH"
# 离线构建时将 --fetch 换成固定版本的 tests/mgbench 绝对路径。
R="$D/run.sh"
bash "$R" --catalog
bash "$R" --catalog 'pokec_traversals/*/traversals/*'
bash "$R" --plan-only upstream --help
bash "$R" --plan-only upstream '*' --count 4 --threads 1,4
bash "$R" "$WORK/check" upstream '*' --count 4 --threads 1,4 --num-workers-for-import 2
```

`--fetch` 保留同级的 `$MGBENCH.memgraph` 目录，供原生工具复用。预检可发现依赖、模式、并发和计数错误，实际文件解析在装载期间进行。未指定规模时使用该套件默认规模名，`'*'` 为 168 个默认模板，`'*/*'` 展开到 492 个模板与规模组合。默认 `--fixture sample` 只使用紧凑样本，路径中的 small、sf1 等是生成器的规模名，实际点边数以 report.json 为准。

| 工作负载 | 模板数 | 主要覆盖 |
|---|---:|---|
| pokec | 60 | 按属性查点、聚合、边与点写入、路径和邻居 |
| pokec_traversals | 20 | 1 至 5 跳、过滤、变长、环、完整节点 |
| pokec_parallel_runtime | 27 | 同组查询的运行时选择 |
| pokec_planner_optimizations | 5 | 排序、计数、BFS、前缀和 OR |
| ldbc_interactive / ldbc_bi | 12 + 12 | 社交图交互及分析查询 |
| demo / cartesian | 2 + 3 | 点查、全量返回、笛卡尔积和连接 |
| supernode / hub_edge_rewrite / high_write_set_property | 3 + 1 + 2 | 热点 MERGE、删边再建、20 属性并发写 |
| text_search_index / text_search_edge_index | 6 + 6 | 节点和边全文、正则、遍历、增删 |
| vector_search_index / vector_search_edge_index | 4 + 4 | 节点和边 Top 10、遍历、增删 |
| load_parquet | 1 | Parquet 批量写入 |

### 复现官方 Pokec Small 校验

此例独立于合成图 CRUD 测试。在上面的构建环境中执行。预期导入 10,000 个节点和 121,716 条关系。verified.json 应有 60 个模板、120 个校验窗口、0 个错误。单独压测时换用新目录和 `--phase measure`。

```bash
bash "$R" --prepare-data pokec/small --cache-directory "$WORK/cache"
bash "$R" "$WORK/pokec-check" upstream pokec/small --fixture upstream \
  --cache-directory "$WORK/cache" --offline --phase validate --count 4 \
  --threads 1,4 --seed 2026 --num-workers-for-import 2 --timeout 90
```

## 负载模式

```bash
# 定时运行，使用 Demo 的 20,000 个节点与 50,000 条边
bash "$R" "$WORK/timed" upstream demo/default/test/get_node_by_id \
  --fixture upstream --threads 1,4 --warmup 4 --duration 10 --report-interval 1
# 社交图的写、读、更新、分析比例，按固定种子抽样
bash "$R" "$WORK/traffic" upstream 'pokec/small/basic/*' \
  --workload-realistic 200 20 30 10 40 --threads 1,4 --seed 2026
# 每个目标在背景负载下独立测试，最后一个百分比代表目标查询
bash "$R" "$WORK/mixed" upstream 'pokec/small/basic/*' \
  --workload-mixed 100 10 40 10 20 20 --threads 4
# 自动估算固定批次大小
bash "$R" "$WORK/auto" upstream pokec_traversals/small/traversals/expansion_2_analytical \
  --single-threaded-runtime-sec 1 --warm-up hot --repeat 3
```

- 模式支持多个 `suite[/variant[/group[/query]]]` 和 shell 通配符，注意引用星号。混合模式限定同一套件和规模。非零权重必须有对应类型的查询。
- `--threads` 等同于 `--num-workers-for-benchmark`。每个客户端持有独立连接，线程在屏障后启动。每次只测一个数据库，逐窗口交换先后顺序。导入时按 `--num-workers-for-import` 并发提交分批数据，先写节点再写边。
- `--phase validate` 只做固定请求校验，不预热、不校准、不生成性能数据。`--phase measure` 只计时，消费结果但跳过结果摘要和双库比对。默认 `both` 在同一套件中先预检，预检每窗口使用最大并发数个请求，混合负载使用所选批次。预检失败则不进行性能测试。需要独立进程和明确验收时分两次运行。
- `--count` 是每库每窗口总请求数，至少等于最大并发。定时模式 `--duration` 或 `--time-depended-execution` 循环使用同一份输入，默认长度为 256 或最大并发数中的较大者。两库独立截止，不补齐请求。写入仍会消耗预留 VID，长时间追加应分批重建。
- cold 无显式预热，hot 预热与客户端数相同的请求，vulcanic 重放整批，也可指定 `--warmup N`。`--single-threaded-runtime-sec` 分别调用上游 get_query_cache_count，预热后从 1 条开始按需扩大 10 倍，取两库估计值中较小者，至少满足最大并发和 `--query-count-lower-bound`（默认 30）。缓存按数据、版本、机器、配置和数据库区分，并按查询文本检查变更。可用 `--no-load-query-counts`、`--no-save-query-counts` 禁用读取或写入。
- 各窗口建立新的客户端。校准、预热、正式窗口中的写入都在计时区间外恢复。默认 `--isolation graph` 对初始图只有 User 和 Friend、无 property 属性的 Pokec 做逆向清理，检查恢复后的计数。其他写入和 `--isolation reload` 会在写完后重导，并核对输入摘要。只读窗口复用图。`--isolation restart` 还在每个窗口预热前重启本次创建的两个实例。以上均不清空操作系统缓存。
- `--max-retries` 默认为 49，计入首轮共 50 次尝试，与上游 Python 客户端的尝试上限一致。只重试 PG 40001、40P01 和 Neo4j 的死锁事务，退避计入延迟。可设为 0 暴露原始冲突。Parquet 已按批提交，不重放整个文件。超时按单条数据库请求设置，默认 30 秒。

## 数据源

`--fixture upstream` 使用上游规模。Demo、热点、笛卡尔、全文、向量按相应规模生成共享数据。Pokec 和 LDBC 从固定工作负载的 URL 获取文件。默认目录为 `~/.cache/pgadj-mgbench/datasets`，可用 `--cache-directory DIR` 指定缓存根目录，或用 `--data-dir ROOT` 指定已有数据根目录。可先运行 `bash "$R" --prepare-data pokec/small`，实测再加 `--offline`，避免跑分时下载。Pokec Small 固定 SHA-256，其他下载在首次成功后记录本地摘要。LDBC 的 tar.zst 需要 zstd。解压目录和用户提供的 CSV、JSONL 由使用者管理。上游对部分 LDBC 规模标注的 1/1 为占位值，这些规模仍需核实真实点边数。缺失文件、解析错误或已知规模不匹配会失败。C32 物理 VID 从 1 开始，导入器先把乱序的 Pokec 节点按 ID 排序，绝不把输入文件当作命令执行。

| 目录 | 文件格式 |
|---|---|
| ROOT/pokec/small 等 | 上游同名 .cypher 或 .cypher.gz，支持连续 ID 的单行 CREATE 和 MATCH … CREATE Friend。也支持 users.csv 与 friendships.csv，节点 id 从 1 连续递增，边列为 user_id、friend_id |
| ROOT/ldbc_interactive/sf1 等 | 递归读取原始 `*_0_0.csv` 等管道符分隔的分片，参数放入 parameters/interactive_*.txt |
| ROOT/ldbc_bi/sf1 等 | initial_snapshot 下按实体或关系目录存放带表头的 .csv 或 .gz 分片，参数放入 parameters/bi-*.csv |
| 上述三个目录的通用格式 | vertices.jsonl 和 edges.jsonl。每行分别为 `[["User"],{"id":1,"age":20}]` 和 `[1,2,"Friend",{}]`，边端点引用从 1 开始的节点行号。LDBC 仍需参数文件 |
| ROOT/load_parquet/default | nodes_1m.parquet，列为 id、name、city、age。缺省路径为构建目录 native/workloads/resources |

## 执行差异与校验

- 结果报告的 templates 字段记录来源方言和改写模式。查询使用 pgadj.cypher 和 Neo4j Bolt。无序结果比较保留重复项的摘要，有序 LDBC 结果比较返回顺序。数字归一化到小数点后七位。单条最短路允许同长路径，比较两端和长度。没有确定顺序的单行模式增加按 ID 排序。空标签节点使用 Empty，七个共现标签映射到 pgadj 的同一个 label_id。
- 过滤最短路直接使用 pgadj 原生 Cypher。对于 MATCH 自身 WHERE 顶层合取项中的 `all(x IN nodes(p) WHERE x.age >= 18)` 等仅依赖当前节点和常量的谓词，在单向、双向搜索中先过滤端点和候选节点，再加入访问集合。原始 WHERE 仍会复核。外层 OR、跨变量和 WITH 后置过滤均不提前。旧的 `--native-filtered-path` 仅保留命令兼容。通用 BFS 比较可达点数，深度上限 64。LDBC 使用 UTC 字符串、预绑定日期窗口和毫秒差计算，未进行官方审计。
- 并行套件默认移除 Neo4j 的 parallel 提示。可通过 `--neo-parallel` 请求支持该运行时的 Neo4j 版本，`--database-workers` 设置 PostgreSQL max_parallel_workers_per_gather。设置上限不证明查询实际采用了并行计划。
- 全文使用 PostgreSQL GIN、pg_trgm 和 Neo4j FULLTEXT，比较命中 ID，不比较专有相关度分值。向量默认采用两库精确欧氏距离扫描，`--vector-index` 要求 pgvector HNSW 和 Neo4j 向量索引，比较 Top 10 业务 ID。近似搜索的差异会导致校验失败。Parquet 使用 DuckDB 读取，按 1,024 行 UNWIND 提交。
- 校验时两库共享输入。并发混合读写可以看到不同快照，标记 final-state，仅检查最终图。其余场景还比较逐请求结果。Pokec 快速恢复前对比已提交的变更及单模板预期写入数，重导模式对比全图。每套件在校验阶段结束时核对节点、关系及端点属性多重集，检查 pgadj 入边、出边与底表的 EID、类型、端点及可见 TID。具有完全相同标签和属性的节点无法通过属性摘要区分。
- 通用输出为 plan.json、sources.json、report.json 和 verified.json。报告记录两个阶段、数据摘要、CPU 分配、cgroup 可见限额、内存设置、版本和扩展二进制摘要。校验另写 validation.csv。性能阶段写 comparison.csv，成功后导出两库分窗口 JSON 和上游 compare_results.py 生成的 HTML。计时含驱动、通信、结果消费和重试。QPS 按完整请求计算，多事务请求不能直接记作事务 TPS。CPU、采样 RSS、物理读写及 PG WAL 来自本机，聚合 RSS 可能重复计算共享页。HTML 使用上游差异阈值，CSV 保留所有窗口。失败返回非零，可用 `--fail-fast` 提前停止。单独的 measure 成功只表示压测已完成。

## 原版工具

```bash
bash "$R" --native benchmark --help
bash "$R" --native graph_bench --help
bash "$R" --native validation --help
bash "$R" --native benchgraph -h
bash "$R" --native compare_results --different-vendors \
  --compare "$WORK/check/neo4j-sample-1w-1.json" "$WORK/check/pgadj-sample-1w-1.json" \
  --output "$WORK/compare.html"
```

`--native` 在 native/ 下直接启动上游 benchmark、python_client、graph_bench、validation、compare_results、benchgraph 或 zip_benchgraph。传入绝对路径。原版保留上游支持的数据库、自动下载、缓存、自定义负载、授权、原生进程、Docker、外部数据库、内存分析和 HA 选项。它遵循上游生命周期，可能清理目标库，只能用于专门准备的测试实例。pgadj 对比请用双库入口。

原版 Python 客户端需要额外安装 native-requirements.txt。构建前若指定完整 Memgraph 源码已配置的 `MG_NATIVE_BUILD` 绝对路径，脚本会构建并安装上游 C++ 客户端。也可直接传入已编译的 `--client-binary`。Docker 需独立准备镜像。8 个 HA 拓扑需要上游 tests/e2e、相关 Python 依赖、Memgraph 二进制和有效的企业许可。以上专有运行环境不由 pgadj 模拟。
