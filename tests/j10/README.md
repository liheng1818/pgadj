# pgadj 0.8-J10 开发记录与复现

基于 03092ff，保留 PostgreSQL 18、AGE 派生前端和原生邻接读路径。J10 是开发里程碑，SQL 扩展版本仍为 0.8.0。运行时数据来自冻结图，顶点和边仍在 PostgreSQL Heap。J10 没有改变 NODE、Relationship XD、Dense 三个 Store 的页格式，也没有增加第四个 Store。这里的 Python 文件为测试客户端及离线统计脚本。

## 每阶段交付及边界

| 阶段 | 代码 | 新验证与适用条件 |
|---|---|---|
| A | gx_bind、gx_eval、gx_stage、gx_result | 按作用域处理 ORDER BY、WITH 和聚合。将表达式中的聚合拆成内部列，最后求标量。测试空输入、嵌套 NULL、整数与浮点边界和非法作用域。尚无完整的静态类型系统 |
| B | gx_demand | 绑定后反向传播路径、属性和长度需求，保留聚合及 DISTINCT 键。只裁剪简单未用变量或直接属性。检查命名和匿名路径、列表、别名、排序与分组 |
| C | storage/program.inc、gx_match | 单步已绑定端点通过 stream_rewind 定向定位，复用独立游标。存在性检查允许早停，行输出保留平行边。无排序、聚合和去重的有界投影可以停止遍历。仍物化阶段输出 |
| D | gx_frontier、gx_stage、gx_reduce | 在 WITH 边界比较合法候选，解释估算、实际访问和回退。增加 WHERE 等值键、附加谓词和可证明函数依赖的分组列。独立开关测量在 extra.json。未采样的阶段估算计数为 0，不代表估算输出是 0 |
| E | gx_bidirectional、gx_match | 已知两端时分层扩展较小前沿，按固定交会深度拼接左右前驱 DAG。单距离省略前驱，一对多保留单源复用。验证有向、反向、无向、多条等长路径、重边、不可达、深度上限和使用边属性的路径。仍受 128 层保护 |
| F | gx_factor、storage/program.inc | 仅投影阶段可按 TID 分窗排序，重排后仍按 VID、VM 和当前快照校验。相同直接属性投影可共享。全局 COUNT 对独立固定分支按重数相乘，同一 MATCH 内类型重合时保留逐边检查。验证空分支、平行边、同类型、NULL、布尔与长文本。批量路径采用阈值，未根据硬件标定 |
| G | gx_search、gx_cache | 连通固定步长模式使用子集动态规划，在最多 8 个分支内枚举合法顺序和方向。保留一个最优前缀，超预算或含不安全依赖时沿用原执行。复合标签支持键定位。缓存按后端隔离，32 个语法槽，每槽最多 4 个候选顺序。检查角色、图代次、关系标识、相对变量槽、形状、估算值和关系缓存失效。每次重绑参数与模型。参数测试覆盖 4 个目标键、通用预备计划、DDL 和重建图 |
| H | grammar/cypher_gram.y、gx_result、tests/j10 | 同名列 UNION 和 UNION ALL，查询开头的独立只读 CALL 子查询、无标签扫描、模型内无类型关系与定长边属性图样。含真实 TCK 子集和完整静态 21 条只读查询测试。相关子查询、任意过程调用、写查询及完整 TCK 尚未支持 |

源码文件名前的 gx_ 在 src/cypher/ 下，后缀为 .inc。解析后的 AST 在后端复用。每次执行仍在当前快照下重新加载映射、生成槽和确定运行时路径。选择时不识别 LDBC 的查询编号、表名或业务标签。两个专门的旧入口继续保留。本轮测试始终用六参数 pgadj.cypher_native。

跨库参考包括 [Neo4j BiDirectionalBFS](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/cypher/runtime-util/src/main/java/org/neo4j/internal/kernel/api/helpers/traversal/BiDirectionalBFS.java)、[CachingExpandInto](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/cypher/runtime-util/src/main/java/org/neo4j/internal/kernel/api/helpers/CachingExpandInto.java) 与 [IDPQueryGraphSolver](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/cypher/cypher-planner/src/main/scala/org/neo4j/cypher/internal/compiler/planner/logical/idp/IDPQueryGraphSolver.scala)。pgadj 采用适配自身数据结构的 C 实现，搜索仅为有界子集 DP。

## 可关闭的实验能力

所有开关默认开启。在新会话先执行 LOAD 'pgadj'，再用 SET 设置。执行 EXPLAIN (ANALYZE, TIMING OFF, BUFFERS, FORMAT JSON) 可查看对应的 Graph decisions 和实际计数。旧版 pgadj.enable_frontier_paths、pgadj.enable_graph_costs、pgadj.enable_trail_batch 仍可用于对照。

| PostgreSQL 参数 | 主要计数 |
|---|---|
| pgadj.enable_bidirectional | Bidirectional searches、Distance answers、BFS reuses |
| pgadj.enable_batch_tid | TID windows、TID keys、Vertex heap block runs |
| pgadj.enable_factor | Factorized inputs、Logical products |
| pgadj.enable_pattern_search | Orders costed、Patterns reordered、Pattern budget skips |
| pgadj.enable_plan_cache | Syntax hits、Pattern plan hits、Stale orders |

## 证据与快速校验

在解压目录运行 sha256sum -c SHA256SUMS。再进入 pgadj-j10/tests/j10，运行 python3 report.py build/report。离线复算需要 Python 3 与 pandoc，不需要数据库。源码差异位于 pgadj-j10/J10-engine.patch。它以 J9 的 03092ff 为基准，完整源文件已包含改动，无须重复应用。

- reference/ 是 J9 评审的三份高出度观测和语义记录。review-neo.json 保存独立的 Neo4j 参考结果。verify.py 同时核对开启与关闭前沿优化的查询。语义比较接受两边均拒绝，错误码没有要求相同。
- results/bench.json、plans.json.gz、abba-0 至 abba-3 和 checksums.txt 是正式热测、诊断计划、同库交替测试和停库校验。before-composite-fix.json.gz 仅用于审计一次发现的误选。发布前仅调整 C 变量声明位置以消除 PGXS 警告，直接构建的 .text 段与正式测试一致，见 binaries.txt。
- results/tid.json 中的 Vertex heap block runs 记录连续访问段数，Stage bytes sampled 是退出阶段时的分配量采样。当前未对进程峰值、磁盘物理读取或临时排序溢出进行独立归因。
- tck-cases.json 由 tck.py 从 [openCypher TCK 固定提交](https://github.com/opencypher/openCypher/tree/007895aff5f33097d67b2e48a0a2babd6bd18590/tck/features/expressions) 中提取及转换。保留场景名、相对路径、文件摘要、语句和期望行。协议和署名见 LICENSE-openCypher、NOTICE-openCypher。可选设置 OC_ROOT 为上述提交的本地 Git 工作树以逐项核对。

## 构建核心

~~~bash
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no install
~~~

源代码自带 AGE 派生的 C 词法与语法前端。安装 pgadj 即可，不依赖 AGE、PL/Python 或 pgadj_cypher。建库和索引管理复用原有 PostgreSQL 工具。管理员在每个新连接执行 LOAD 'pgadj' 以注册规划钩子。

## 查询

新入口接受图名、Cypher 文本、整数参数名数组、bigint 值数组、文本参数名数组、文本值数组。字段按 AS 指定的 PostgreSQL 返回类型转换。以下示例要求已装载本包 SF1 数据并登记 models.sql。第一个查询返回原始 IS3 的四列。

~~~sql
LOAD 'pgadj';
SET pgadj.enable_vm=on;
PREPARE friends(bigint) AS
SELECT * FROM pgadj.cypher_native('sfadj',$cy$
  MATCH (n:Person {id:$personId})-[r:KNOWS]-(friend)
  RETURN friend.id AS personId, friend.firstName AS firstName,
         friend.lastName AS lastName, r.creationDate AS friendshipCreationDate
  ORDER BY friendshipCreationDate DESC, toInteger(personId) ASC
$cy$, ARRAY['personId'], ARRAY[$1], '{}'::text[], '{}'::text[])
AS t(id bigint, fn text, ln text, since bigint);
EXPLAIN (ANALYZE, TIMING OFF) EXECUTE friends(32985348839299);
EXECUTE friends(32985348839299);
~~~
## 重放测试

从源码根目录执行。测试脚本要求 PostgreSQL 18 的服务器头文件和可复制的未安装 pgadj 的 Debian 风格测试前缀。客户端使用 Python 3.11 或更高版本和 psycopg2，离线生成报告使用 pandoc。测试驱动计时包括发起 EXECUTE 和收全行，不包括答案比对和计划采集。

~~~bash
export LAB_ROOT=/path/to/lab
export PG18_PREFIX=/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
# 使用测试环境中独立解包的 PostgreSQL 时，需解析 liburing.so.2 等动态库。
# 下行将 $LAB_ROOT/libs/usr/lib/x86_64-linux-gnu 和 $LAB_ROOT/v/bin 加入搜索路径。
pushd tests/j10
source ../ldbcprops/env.sh
popd
"$PG18_PREFIX/lib/postgresql/18/bin/postgres" --version
python3 -c 'import psycopg2'
bash tests/build.sh normal
bash tests/j10/small.sh
bash tests/j10/small.sh audit
bash tests/j10/small.sh verify
bash tests/j10/small.sh dense
bash tests/j10/small.sh tck
(cd tests/j10 && python3 report.py build/report)
~~~

全量重放另需 tests/i/manifest.json 指定的 SF1 输入、zstd、C++ 编译器、CPU 0 和 1、可写的 /dev/shm 和至少 4 GiB 空闲磁盘。请使用独立测试目录，设置好 LAB_ROOT 与 SF1_DIR。数据库文件和输入 CSV 不在源码包中。init 会创建专用测试实例，stop 会正常停库并校验数据页。原始证据随包保存，请在独立副本重放，避免覆盖测量记录。

~~~bash
cd tests/j10
bash cluster.sh init
bash cluster.sh ../i/verify_input.py
bash cluster.sh ../i/index.py
bash cluster.sh setup.py
bash cluster.sh attributes.py
bash cluster.sh run.py check
bash cluster.sh bench.py
PGADJ_J9_SO=/absolute/path/to/J9/pgadj.so bash recheck.sh
bash cluster.sh stop
python3 report.py build/report
~~~
