# 用 mgbench 对比 pgadj 和 Neo4j

本目录给 [Memgraph mgbench](https://github.com/memgraph/memgraph/tree/d7762c23bccc7445a37620373b706a6672580bf0/tests/mgbench) 的 Python 客户端增加 pgadj 适配。使用上游的 `benchmark.py`、工作负载发现、查询生成、固定批次多进程执行、Realistic 调度及延迟统计。pgadj 通过 psycopg2 预备语句调用 `pgadj.cypher()`，Neo4j 使用 Python 驱动的 Bolt 会话。

支持两个本地新建实例上的 15 项测试。Demo 的生成器、查询文本和参数来自上游，补丁允许两个数据库使用它。其余 14 项属于本项目的自定义负载。结果是这组客户端和服务器的端到端测量，不能作为未经修改的上游全套结果或 LDBC 审计分数。构建目标是 mgbench Python 客户端，不需要 Memgraph 服务器或 C++ Bolt 客户端。

## 准备

使用 Linux、普通用户、Python 3.10–3.13（fork）、JDK 21、GNU patch、Git、taskset。先按仓库根目录说明编译安装 pgadj 到 PostgreSQL 18。准备 Neo4j Community 5.26.12 解压目录和可用的回环端口。实测每次运行约需 1.5 GiB 空间，实例会保留，以便复核。两个数据库的认证仅适合单用户隔离测试环境。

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

已有固定版本的源码时可直接执行最后一行。构建脚本先校验 38 个 Python 源文件的 SHA-256，再将它们复制到新目录，应用补丁，复制项目负载与共享的 CRUD 脚本，编译 Python 字节码并执行 6 项测试。修改适配器后应重新构建到新目录。

## 运行

```bash
export PGPORT=55531 NEO_PORT=17731
bash "$D/run.sh" "$WORK/smoke" smoke
bash "$D/run.sh" "$WORK/all" compare

# 仅复查边点查、邻接 Top 20 和热点写入
bash "$D/run.sh" "$WORK/subset" compare ER RL hot
```

每次使用全新的输出目录，拒绝覆盖。两个服务器分别绑定逻辑 CPU 0–2，客户端默认绑定 3。若机器开放至少 7 个逻辑 CPU，可先设 `export CLIENT_CPUS=3-6` 让四个客户端进程分开调度。绑定不保证独占 CPU。两个数据库同时驻留、依次承压。PG 共享缓冲区与 Neo4j 页缓存各 768 MiB，Neo4j 堆上限 1750 MiB，PG 开启 fsync、同步提交和 full_page_writes，关闭 JIT。服务器只监听回环地址。结束时关闭本次启动的实例。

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

Demo 用固定种子 2026 生成 2 万节点、5 万条边。两端对同一份生成器输出做批量导入。CRUD 图使用 [原有数据定义](../crud/setup.sql) 和 [相同的 Cypher](../crud/cases.tsv)，初始 10 万节点、100 万条边，前 4 万个节点各有 25 条出边。导入不计时。两轮共用实例，写入键池按轮次和并发度隔离，读源不会被修改。热点源节点的度数随测试增长。混合模式的读写位于不同的源键区间，适用于测资源竞争。

|模式|并发|轮次|每库每窗口的预热和计时请求数|
|---|---|---|---|
|smoke|4|1|每项 12 + 64，仅验证功能|
|compare|1、4|2|读与 Demo 500 + 3200，写 120 + 500，混合 400 + 2000|

## 计时与验证

- 对比模式按场景、并发度轮换先测的数据库，第二轮反转次序。每对请求的查询文本与参数序列必须具有相同摘要。混合模式由上游按权重抽样，实际比例见 JSON 的 operations。
- 固定批次绕过自动校准和重复写入。每进程一个连接，在同一连接上执行预热，所有进程就绪后统一开始。计时区间从屏障释放到最后一个进程完成，包含结果消费、断言和重试。共享内存收集各进程结果。每个请求单独自动提交，成功请求数除以墙钟秒数得到 TPS。Top 20 也只计一次。
- 只对 PostgreSQL 40001、40P01 及 Neo4j DeadlockDetected 最多重试三次。其他异常、空跑、输入不一致、校验失败均中止报告。重试计数仅包含计时请求。
- 重建预热与计时后的预期图，逐项核验所有 V 节点、R 边及其属性，核验 pgadj 的 OUT、IN 全量展开与边表中的 EID、端点、类型、可见 TID。Demo 是只读查询，单独校验加载数量和每次返回的业务键。
- 两轮汇总吞吐为总成功请求数除以总秒数，P50、P95、P99 是两轮对应分位数的算术平均。单轮使用上游统计函数。本机短测受 JVM、缓存、磁盘及两种驱动开销影响，不能直接外推为内核吞吐上限。

## 输出

每次运行保留 raw 目录中的 mgbench JSON、driver.log 中的完整调用参数、run.log、构建标识、校验摘要 verified.json、逐窗口结果 windows.csv、汇总 comparison.csv 和可离线查看的 comparison.html。使用以下命令在数据库关闭后复核结果与摘要的一致性并重建报告。该步骤复用在线验证结论，不会重新扫描数据库。

```bash
(cd "$WORK/all" && python3 "$MGBENCH/report.py")
```
