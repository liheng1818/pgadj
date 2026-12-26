# 用 mgbench 对比 pgadj 和 Neo4j

openGauss 7.0.0 的单库端到端校验见 [P3 GraphCRUD](../../../ports/opengauss/p0/README.md#p3-6--mgbench-graphcrud-端到端校验)。该入口使用相同的 GraphCrud 工作负载、原始 Cypher、参数生成器和结果校验，使用 openGauss libpq 连接独立测试库。

本目录给 [Memgraph mgbench](https://github.com/memgraph/memgraph/tree/d7762c23bccc7445a37620373b706a6672580bf0/tests/mgbench) 的 Python 客户端增加 pgadj 适配。使用上游的 `benchmark.py`、工作负载发现、查询生成、固定批次多进程执行、Realistic 调度及延迟统计。pgadj 通过 psycopg2 预备语句调用 `pgadj.cypher()`，Neo4j 使用 Python 驱动的 Bolt 会话。

[上游 16 套负载与 168 个模板](UPSTREAM.md) 已接入双库入口，支持按路径选场景、分批导入、混合与定时测试、结果和最终图校验、资源采样、原版报告导出。用 `bash "$D/run.sh" --catalog` 查看目录，或用 `bash "$D/run.sh" "$WORK/check" upstream '*' --threads 1,4 --count 4` 运行默认小样本。真实数据、查询改写和依赖说明见上游指南。原生工具使用独立的 `--native` 入口。

下文的 smoke 和 compare 是原有的 15 项双库测试。Demo 的生成器、查询文本和参数来自上游，补丁允许两个数据库使用它。其余 14 项属于本项目的自定义负载。结果是这组客户端和服务器的端到端测量，不能作为未经修改的上游全套结果或 LDBC 审计分数。构建目标是 mgbench Python 客户端，不需要 Memgraph 服务器或 C++ Bolt 客户端。

## 一条命令比较点边增删改查

完成下方准备后，使用以下命令。首次运行只需指定一个全新的结果目录。

```bash
bash "$D/run.sh" "$WORK/crud" crud
bash "$D/run.sh" "$WORK/read" crud NR ER --threads 1,4,16 --warmup 200 --count 2000
```

`crud` 是 `compare NC NR NU ND EC ER EU ED` 的简写。默认 10 万点、100 万边、1 和 4 并发。终端显示两库 TPS、P95、P99 和吞吐比，详细结果见 comparison.csv 和 comparison.html。大机器分阶段执行见 [远端 CRUD 任务书](HOST_VALIDATION.md) 和 [差距评估方法](CRUD_METHOD.md)。

## 准备

使用 Linux、普通用户、Python 3.10–3.13（fork）、JDK 21、GNU patch、Git、taskset。先按仓库根目录说明编译安装 pgadj 到 PostgreSQL 18。准备 Neo4j Community 5.26.12 解压目录和可用的回环端口。原 small 规模每次约需 1.5 GiB 空间，实际用量随规模、写入量和日志配置变化。实例目录会保留，以便复核。两个数据库的认证仅适合单用户隔离测试环境。

在 pgadj 仓库根目录执行，路径按本机替换。以下操作只取固定版本的上游源码。使用上游文件时请查看该版本的 [许可证](https://github.com/memgraph/memgraph/blob/d7762c23bccc7445a37620373b706a6672580bf0/licenses/BSL.txt)。

```bash
D="$PWD/benchmarks/cypher/mgbench"
WORK=$(mktemp -d)
python3 -m venv "$WORK/venv"
source "$WORK/venv/bin/activate"
python3 -m pip install -r "$D/requirements.txt"
git init -q "$WORK/memgraph"
git -C "$WORK/memgraph" remote add origin https://github.com/memgraph/memgraph.git
git -C "$WORK/memgraph" sparse-checkout set tests/mgbench licenses
git -C "$WORK/memgraph" fetch --depth=1 --filter=blob:none origin "$(cat "$D/UPSTREAM")"
git -C "$WORK/memgraph" checkout --detach FETCH_HEAD

export PG_BIN=/opt/pgsql18/bin
export NEO_DIST=/opt/neo4j-community-5.26.12
export MGBENCH="$WORK/mgbench"
bash "$D/build.sh" "$WORK/memgraph/tests/mgbench" "$MGBENCH"
```

已有固定版本的源码时可直接执行最后一行。构建脚本先校验 38 个 Python 源文件及 15 个上游附属文件的 SHA-256，再将它们复制到新目录，应用补丁，复制项目负载与共享的 CRUD 脚本，编译 Python 字节码并执行自动化测试。修改适配器后应重新构建到新目录。

## 调整规模、并发和分布

每次运行用一份计划初始化两个数据库，所有参数都在启动前确定。可以用同一份构建重复跑不同规模。只想检查参数时，直接在源码目录使用 `--plan-only`，只需要 Python 标准库。它检查 ID 预算、写入键池和连接数，输出计划，不启动数据库或生成整张图。

```bash
bash "$D/run.sh" --plan-only compare --scale 1000 --threads 1,4,16 --distribution powerlaw
bash "$D/run.sh" "$WORK/tiny" smoke --size tiny --threads 1,4,16 --distribution uniform
bash "$D/run.sh" "$WORK/skew" smoke --vertices 10000 --edges 100003 --threads 1,4,16 --distribution zipfian --seed 99
bash "$D/run.sh" "$WORK/hub" compare ER RC RL hot --scale 0.1 --threads 1,4,16 --distribution supernode
```

`--size`、`--scale` 和 `--vertices` 三选一。省略时使用 small。`--scale` 乘以 100,000 必须是正整数。`--edges` 可独立覆盖默认的 10 倍节点数。节点和边均至少 4 个，初始图无自环和重边，边数不能超过 V × (V−1)。写入场景还需足够的空闲端点、已有边和新边。

|预设|倍数|初始节点|默认初始边|
|---|---:|---:|---:|
|tiny|0.1|10,000|100,000|
|small|1|100,000|1,000,000|
|medium|10|1,000,000|10,000,000|
|large|100|10,000,000|100,000,000|
|xlarge|1000|100,000,000|1,000,000,000|

`--threads` 是逗号分隔的不重复正整数。每个值单独运行，每个客户端是一个进程和一条连接。默认 smoke 使用 4，compare 使用 1,4。多档并发顺序执行，不能相加。示例中的 128 并发需要增加连接预算。

```bash
PG_MAX_CONNECTIONS=131 bash "$D/run.sh" "$WORK/read128" smoke NR --size tiny --threads 128
```

### 四种分布

默认以约 40% 的节点构造有出边的子图，其余节点留给孤立节点删除和热点写入。稀疏图会减少活动节点，稠密图会扩大子图，以容纳指定边数。奇数源节点用于读取，偶数源节点用于写边和属性更新。每个源节点通过互质步长选择互异目标，初始边的 ts 从 1 递增。用 `--seed` 控制访问抽样和写边键分配，默认 2026。初始拓扑由规模与分布确定，Demo 和上游混合操作类型的种子独立。

|--distribution|初始图|访问模式|
|---|---|---|
|uniform|活动节点的出度之差最多为 1|读源均匀随机，写边轮换可用源|
|powerlaw|按源节点排名的 −0.65 次幂分配额外出度，取整并限制在子图容量内|读源均匀抽样，便于观察拓扑本身的影响|
|zipfian|沿用 uniform 拓扑|读源和普通写边源按 Zipf 指数 1 抽样，写入键用尽时换源|
|supernode|两个高出度中心，分别用于读和写，其余出度均衡|约一半读取定向到读中心，写边优先尝试写中心，已连满时换源|

`hot` 总是向同一个源写入互异目标。`NC`、`ND` 和 `NU` 按独立键规则执行。不同分布下可以单独运行 `NR ER RC RL` 观察读偏斜，或运行 `EC EU ED hot` 观察写竞争。极稀疏或极稠密的图可能无法体现明显的度数偏斜。

### 容量与边界

- 上游 mgbench 允许工作负载自定义规模，并发参数要求为正。这里的 xlarge 是最大预设。自定义图使用 pgadj [C32 编码](../../../src/storage/node.c)，VID 和 EID 各自最大 4,294,967,295。预检还会为节点和边创建留出 ID，混合场景按所有请求都可能创建边预留。按默认 10 倍边数，纯读图的 ID 算术上界为 429,496,729 个节点、4,294,967,290 条边。
- 默认 PostgreSQL `max_connections=100`，脚本留出 3 条连接，单档最多 97 个客户端。可通过 `PG_MAX_CONNECTIONS` 调整。Neo4j Bolt 线程池上限设置为 400 与该配置值中的较大者。实际可用并发还受数据库启动限制、进程数、文件描述符、内存、CPU 和写入键池约束。
- 预设和编码边界均不代表实测容量。边每 5,000 条批量导入两库，校验流式扫描，额外使用每条初始边 1 位或每个节点 1 位的去重位图，另保留写入键和请求统计。大规模运行要给两个数据库、索引、事务日志、临时文件和全量验证留足空间。单条 pgadj 测量查询超时为 30 秒。高出度图应先小规模试跑，再逐步增加。

## 运行

```bash
export PGPORT=55531 NEO_PORT=17731
bash "$D/run.sh" "$WORK/smoke" smoke
bash "$D/run.sh" "$WORK/all" compare

# 仅复查边点查、邻接 Top 20 和热点写入
bash "$D/run.sh" "$WORK/subset" compare ER RL hot
```

每次使用全新的输出目录，拒绝覆盖。两个服务器默认绑定逻辑 CPU 0–2，客户端默认绑定 3。用 `DB_CPUS` 和 `CLIENT_CPUS` 指定不重叠的 CPU 列表或区间，Neo4j 的 ActiveProcessorCount 跟随服务端 CPU 数。若机器开放至少 7 个逻辑 CPU，可先设 `export CLIENT_CPUS=3-6` 让四个客户端进程分开调度。绑定不保证独占 CPU。两个数据库同时驻留、依次承压。PG 共享缓冲区与 Neo4j 页缓存各 768 MiB，Neo4j 堆上限 1750 MiB，可通过 `PG_SHARED_MB`、`NEO_PAGECACHE_MB`、`NEO_HEAP_MB` 分别设置这三项的 MiB 数值。PG 开启 fsync、同步提交和 full_page_writes，关闭 JIT。服务器只监听回环地址。结束时关闭本次启动的实例。

|场景名|操作|
|---|---|
|demo|上游 Demo 的 get_node_by_id，返回 NodeA 实体，核验 id|
|NR、ER|按业务键查节点，按两个端点和类型查边|
|RC、RL|一跳出边计数，按时间倒序再按目标升序取 Top 20|
|NU、EU|更新节点、边的 ts 属性|
|NC、EC|创建新节点、在两个已有端点间创建边|
|ND、ED|物理删除孤立节点、已有边|
|EM0、EM1|同一条 MERGE + SET，分别使用未命中和命中键池|
|hot|所有进程向同一源节点新增边，目标互异|
|mix|mgbench Realistic 模式，权重为 80% 读、10% 新增边、10% 更新边|

Demo 使用固定种子 2026 生成独立的 2 万节点、5 万条边。其余 14 项使用动态 CRUD 图和[共享 Cypher](../crud/cases.tsv)。两端使用同一批输入，导入不计时。两轮共用实例，边写入键按轮次和并发度隔离，读源不会被修改。热点源的度数随测试增长。混合读写使用不同源，适合测量资源竞争。

|模式|默认并发|轮次|每库每窗口的默认预热和计时请求数|
|---|---|---|---|
|smoke|4|1|每项 12 + 64，仅验证功能|
|compare|1、4|2|读与 Demo 500 + 3200，写 120 + 500，混合 400 + 2000|

在 smoke 或 compare 中可同时指定 `--warmup W --count N`，设置每库、每场景、每档并发、每轮的预热和计时总数。两者都需覆盖全部客户端。显式请求数超出键池会报错。

使用默认批次时，每个客户端至少预热和计时各 1 次。较高并发会增加请求数，小图可能缩短单项写入批次。如果无法分配足够的互异键，预检会拒绝执行。实际请求数以 `windows.csv` 的 `warmup` 和 `count` 为准。

## 计时与验证

- 对比模式按场景、并发度轮换先测的数据库，第二轮反转次序。每对请求的查询文本与参数序列必须具有相同摘要。混合模式由上游按权重抽样，实际比例见 JSON 的 operations。
- 固定批次绕过自动校准和重复写入。每进程一个连接，在同一连接上执行预热，所有进程就绪后统一开始。计时区间从屏障释放到最后一个进程完成，包含结果消费、断言和重试。共享内存收集各进程结果。每个请求单独自动提交，成功请求数除以墙钟秒数得到 TPS。Top 20 也只计一次。
- 只对 PostgreSQL 40001、40P01 及 Neo4j DeadlockDetected 最多重试三次。其他异常、空跑、输入不一致、校验失败均中止报告。重试计数仅包含计时请求。
- 重建预热与计时后的预期图，逐项核验所有 V 节点、R 边及其属性，核验 pgadj 的 OUT、IN 全量展开与边表中的 EID、端点、类型、可见 TID。Demo 是只读查询，单独校验加载数量和每次返回的业务键。
- 两轮汇总吞吐为总成功请求数除以总秒数，P50、P95、P99 是两轮对应分位数的算术平均。单轮使用上游统计函数。本机短测受 JVM、缓存、磁盘及两种驱动开销影响，不能直接外推为内核吞吐上限。

## 输出

每次运行保留 plan.json 中的规模、分布、种子和并发列表、raw 目录中的 mgbench JSON、driver.log 中的完整调用参数、run.log、构建标识、校验摘要 verified.json、逐窗口结果 windows.csv、汇总 comparison.csv 和可离线查看的 comparison.html。windows.csv 还记录计时读请求数、不同读源数和最热读源命中次数。使用以下命令在数据库关闭后复核结果与摘要的一致性并重建报告。该步骤复用在线验证结论，不会重新扫描数据库。

```bash
(cd "$WORK/all" && python3 "$MGBENCH/report.py")
```
