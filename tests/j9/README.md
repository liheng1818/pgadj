# pgadj 0.8-J9 · 测试与执行路径

基线提交为 aa98128。当前扩展 SQL 版本仍为 0.8.0。六参数入口继续使用 PostgreSQL 18、AGE 派生的 C 前端和 pgadj 的 C 执行器。源码包根目录的 J9-engine.patch 仅包含引擎差异。结果和完整限制见 docs/J9.md。

## 从语义到物理执行

1. src/cypher/gx_bind.inc 与 gx_normalize.inc 处理绑定槽、Map 键、函数检查、分页、规范化布尔条件和固定匿名链的单边分解。每个 MATCH 保持自己的边排除范围。投影保留原始列位置，重复的合法计数可以共用一个路径累计值。
2. src/cypher/gx_estimate.inc 为常量查询分析形态。src/access/program.c 在可适用时把正向执行和允许运行时选路的 CustomPath 提交给 add_path。外层代价是经验先验，按投影、分支、聚合、排序和 LIMIT 估计工作量。无绑定值的通用计划保留执行期选路。实际运行按快照重新解析、加载模型和绑定。
3. src/cypher/gx_frontier.inc 与 gx_cost.inc 按已经物化的输入检查候选合法性。多次出现的 VID 保留重数，IN 集合只判断存在性。正向候选与反向键、反向集合或有序点范围和边范围比较。范围扫描按 pg_statistic、索引规模、排序前缀和内存评估。预算耗尽时恢复正向执行。图内成本为工作量先验，EXPLAIN ANALYZE 的 Graph decisions 与 PostgreSQL 总成本分开解释。
4. src/storage/range.inc 检查部分索引谓词覆盖范围，优先页数较少的合法索引，在当前快照读取 heap 并重查类型。src/storage/program.inc 对首跳进行有上限的抽样。类型与标签的 ANALYZE 频数用于诊断，范围估算仍可能受条件相关性影响。
5. src/cypher/gx_batch.inc 在每个阶段内按 VID、类型、方向、属性号复用邻接。第二次遇到相同键后才缓存，不驱逐递归调用仍可能使用的数组，阶段结束即释放。gx_match.inc 只为已绑定的单边存在性检查缓存端点集合。gx_reduce.inc 处理可证明分组唯一的可选路径计数，gx_stage.inc 用堆维护 TopK。保留旧 BFS、变长展开和按 VID 分批的游标。

## 诊断开关

| 配置 | 默认值 | 用途 |
|---|---|---|
| pgadj.enable_frontier_paths | on | 关闭可回到逐行正向展开，语义修复始终生效 |
| pgadj.enable_graph_costs | on | 关闭仅跳过运行时成本排序，保留合法性、预算和剩余谓词检查 |
| pgadj.enable_trail_batch | on | 控制按 VID 分批、邻接缓存与存在性集合复用 |
| pgadj.verify_frontier_estimates | off | 开启会额外读取完整首跳，诊断用，不参与决策或正式计时 |

## 证据

- accept.py 继承 99 项验收。对有路径断言的用例，先核对默认成本策略与关闭图访问优化的答案，再关闭成本排序检查原始路径机制及预算回退。
- audit.py 和 workload.py 增加 53 项。neo.json 及 neo-semantics.json 为上次评审的 Neo4j 留档，根目录下的 pg.json 及 pg-semantics.json 为 J8 留档。J9 重跑数据写入 results。小图固定为仓储运输网络，涵盖同一查询中三条合法访问路径的竞争、重边、跨 MATCH、空集合、非聚合展开、参数化 LIMIT 等。
- bench.py 使用 tests/h/queries 的 21 份 Cypher 和 tests/i 的五组参数及参考答案。Python 是计时客户端。诊断与原始计划在 results/estimates.json 和 results/plans.json.gz。diagnostics.py 记录 20 组独立首跳计数及 140 对包含预热的开关测试。recheck.sh 需要单独准备 J8 二进制，按 J9、J8、J8、J9 执行五项复测。
- 离线复算只需 Python 3 和 pandoc，在 tests/j9 下运行 python3 report.py build/report。report.py 核对冻结的模板、答案哈希、计划、轮次、索引大小及同库复测。数字按各参数正式轮时延中位数等权平均。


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

六参数入口从原始 Cypher 直接建立 C 操作序列。SQL PREPARE 保存外层计划，Cypher 的解析和绑定在每次执行时完成。两参数和三参数重载保留 J5/J6 的单点与路径访问能力。单独的 J4 比较资料仍在源码包中。

## 重放测试

从源码根目录执行。测试脚本要求 PostgreSQL 18 的服务器头文件和可复制的未安装 pgadj 的 Debian 风格测试前缀。客户端使用 Python 3.11 或更高版本和 psycopg2，离线生成报告使用 pandoc。测试驱动计时包括发起 EXECUTE 和收全行，不包括答案比对和计划采集。

~~~bash
export LAB_ROOT=/path/to/lab
export PG18_PREFIX=/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
# 使用测试环境中独立解包的 PostgreSQL 时，需解析 liburing.so.2 等动态库。
# 下行将 $LAB_ROOT/libs/usr/lib/x86_64-linux-gnu 和 $LAB_ROOT/v/bin 加入搜索路径。
pushd tests/j9
source ../ldbcprops/env.sh
popd
"$PG18_PREFIX/lib/postgresql/18/bin/postgres" --version
python3 -c 'import psycopg2'
bash tests/build.sh normal
bash tests/j9/small.sh
bash tests/j9/small.sh audit
(cd tests/j9 && python3 report.py build/report)
~~~

全量重放另需 tests/i/manifest.json 指定的 SF1 输入、zstd、C++ 编译器、CPU 0 和 1、可写的 /dev/shm 和至少 4 GiB 空闲磁盘。请使用独立测试目录，设置好 LAB_ROOT 与 SF1_DIR。数据库文件和输入 CSV 不在源码包中。init 会创建专用测试实例，stop 会正常停库并校验数据页。原始证据随包保存，请在独立副本重放，避免覆盖测量记录。

~~~bash
cd tests/j9
bash cluster.sh init
bash cluster.sh ../i/verify_input.py
bash cluster.sh ../i/index.py
bash cluster.sh setup.py
bash cluster.sh attributes.py
bash cluster.sh run.py check
bash cluster.sh bench.py
bash cluster.sh diagnostics.py
PGADJ_J8_SO=/absolute/path/to/J8/pgadj.so bash recheck.sh
bash cluster.sh stop
python3 report.py build/report
~~~
