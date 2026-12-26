# 在 pgadj 中运行上游 mgbench

固定版本为 [memgraph/memgraph d7762c2](https://github.com/memgraph/memgraph/tree/d7762c23bccc7445a37620373b706a6672580bf0/tests/mgbench)。构建会校验 38 个上游 Python 文件及 15 个附属文件。原版保存在构建目录的 `native/`，pgadj 的双库入口复用该版本的工作负载注册表和查询生成器。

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
- `--count` 是每库每窗口总请求数，至少等于最大并发。定时模式 `--duration` 或 `--time-depended-execution` 重复同一请求序列，比较共同前缀。写负载在计时后补齐较慢一方的后缀。写入会消耗预留 VID，长时间追加、重复导入或删除可能耗尽容量或逐渐形成空操作。请在新目录按批次重建。
- 双库模式中 cold 无显式预热，hot 预热与客户端数相同的请求，vulcanic 重放整批，也可指定 `--warmup N`。不清空 OS 缓存。自动校准各执行一次探测，以较慢一方估算共同批次。预热和校准产生的写入保留在同一图内。每套件、每规模重新装载，同组各窗口共享数据。独立写压测应按场景拆分命令。
- `--max-retries` 默认为 49，计入首轮共 50 次尝试，与上游 Python 客户端的尝试上限一致。只重试 PG 40001、40P01 和 Neo4j 的死锁事务，退避计入延迟。可设为 0 暴露原始冲突。Parquet 已按批提交，不重放整个文件。超时按单条数据库请求设置，默认 30 秒。

## 数据源

`--fixture upstream` 使用上游规模。Demo、热点、笛卡尔、全文、向量按相应规模生成共享数据。真实 Pokec 和 LDBC 要提供 `--data-dir ROOT`。缺失文件、解析错误或已知规模不匹配会失败。上游对部分 LDBC 规模标注的 1/1 为占位值，这些规模仍需核实真实点边数。C32 使用从 1 开始的物理 VID，业务 ID 由属性保存。

| 目录 | 文件格式 |
|---|---|
| ROOT/pokec/small 等 | 上游同名 .cypher 或 .cypher.gz，支持连续 ID 的单行 CREATE 和 MATCH … CREATE Friend。也支持 users.csv 与 friendships.csv，节点 id 从 1 连续递增，边列为 user_id、friend_id |
| ROOT/ldbc_interactive/sf1 等 | 递归读取原始 `*_0_0.csv` 等管道符分隔的分片，参数放入 parameters/interactive_*.txt |
| ROOT/ldbc_bi/sf1 等 | initial_snapshot 下按实体或关系目录存放带表头的 .csv 或 .gz 分片，参数放入 parameters/bi-*.csv |
| 上述三个目录的通用格式 | vertices.jsonl 和 edges.jsonl。每行分别为 `[["User"],{"id":1,"age":20}]` 和 `[1,2,"Friend",{}]`，边端点引用从 1 开始的节点行号。LDBC 仍需参数文件 |
| ROOT/load_parquet/default | nodes_1m.parquet，列为 id、name、city、age。缺省路径为构建目录 native/workloads/resources |

## 执行差异与校验

- 结果报告的 templates 字段记录来源方言和改写模式。查询使用 pgadj.cypher 和 Neo4j Bolt。无序结果比较保留重复项的摘要，有序 LDBC 结果比较返回顺序。数字归一化到小数点后七位。单条最短路允许同长路径，比较两端和长度。没有确定顺序的单行模式增加按 ID 排序。空标签节点使用 Empty，七个共现标签映射到 pgadj 的同一个 label_id。
- pgadj 0.9.0 原生 shortestPath 在 WHERE all 之前选路。默认过滤最短路使用 [filtered_path.sql](filtered_path.sql) 在每轮 pgadj.expand 后过滤年龄并记录前驱。以 `--native-filtered-path` 可复现原生差异。固定种子 2026 时第 4 个请求为 57 到 31。通用 BFS 比较可达点数，深度上限 64。LDBC 使用 UTC 字符串、预绑定日期窗口和毫秒差计算，未进行官方审计。
- 并行套件默认移除 Neo4j 的 parallel 提示。可通过 `--neo-parallel` 请求支持该运行时的 Neo4j 版本，`--database-workers` 设置 PostgreSQL max_parallel_workers_per_gather。设置上限不证明查询实际采用了并行计划。
- 全文使用 PostgreSQL GIN、pg_trgm 和 Neo4j FULLTEXT，比较命中 ID，不比较专有相关度分值。向量默认采用两库精确欧氏距离扫描，`--vector-index` 要求 pgvector HNSW 和 Neo4j 向量索引，比较 Top 10 业务 ID。近似搜索的差异会导致校验失败。Parquet 使用 DuckDB 读取，按 1,024 行 UNWIND 提交。
- 同一窗口两库共享输入。混合并发读写可以看到不同快照，标记 final-state，仅检查最终图。其余场景还比较逐请求结果。每套件核对节点、关系及端点属性多重集，检查 pgadj 入边、出边与底表的 EID、类型、端点及可见 TID。具有完全相同标签和属性的节点无法通过属性摘要区分。
- 输出 plan.json、report.json、comparison.csv、verified.json、两库分窗口 JSON 和上游 compare_results.py 生成的 HTML。只有整轮成功才导出上游格式。计时包含客户端通信、结果消费、归一化、摘要及重试。QPS 按完整请求计算，未必等于事务 TPS。CPU、采样 RSS、物理读写及 PG WAL 取自本机，聚合 RSS 可能重复计算共享页。HTML 使用上游差异阈值，CSV 保留所有窗口。失败返回非零状态，可用 `--fail-fast` 提前停止。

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
