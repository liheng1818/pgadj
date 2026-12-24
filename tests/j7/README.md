# pgadj 0.8-J7 只读 Cypher 执行链路

基线为 J6 的 4c54f58。完整源码在 pgadj-j7/，核心增量在 J7-engine.patch，查询与逐项证据见 docs/J7.md 和 tests/j7/results/。实验安装版本仍为 0.8.0，应在新的测试数据库中安装。已有同版本扩展不会自动获得新增列、记录类型和六参数 SQL 入口。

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

## 源码导航和边界

- src/access/program.c 将六参数标记转换为参数化 CustomPath 和 GraphExpandPipeline CustomScan，负责生命周期、重扫、类型化输入及 EXPLAIN 统计。外层计划仍使用原有函数路径给出的行数和成本先验，未实现完整图感知成本模型。
- src/cypher/gx_catalog.inc 读取注册表，复用点模型和边模型。J7 将同一图的同名点属性映射到同一 heap 列，支持物理标签号、文本分类列和分号分隔列表。logical_type 允许多个物理边类型共享一个逻辑名称。边属性为登记的 bigint 列。
- gx_bind.inc 将 AGE 派生 C AST 绑定到执行槽，按作用域处理 WITH，决定反向展开、候选键查找和提前过滤。gx_eval.inc 支持这些模板用到的属性、列表、日期、CASE 和算术表达式。
- gx_match.inc 处理多模式、可选匹配、边唯一性、零跳和变长路径、最短路径及全部等长前驱。对同一源点和同一模式复用 BFS，换起点就重新构建。gx_stage.inc 使用内存哈希分组、排序和有限 TopK。gx_result.inc 输出原生 PostgreSQL 行、数组和记录数组。src/storage/program.inc 复用 J6 的存储游标、冻结保护、VM 和 TID 读取。
- 均需管理员、主库上的非 SERIALIZABLE MVCC 快照以及已经成功构建的静态冻结图。执行器按阶段处理并可能物化结果，内存保护触发会返回错误，未实现磁盘溢写。支持本次验证的只读语法子集。执行深度上限 128，有变量数和列数限制。不含通用写入、完整 openCypher 和官方 LDBC 混合负载认证。

## 重放测试

从源码根目录执行。测试脚本要求 PostgreSQL 18 的服务器头文件和可复制的未安装 pgadj 的 Debian 风格测试前缀。客户端使用 Python 3.11 或更高版本和 psycopg2，离线生成报告使用 pandoc。测试驱动计时包括发起 EXECUTE 和收全行，不包括答案比对和计划采集。

~~~bash
export LAB_ROOT=/path/to/lab
export PG18_PREFIX=/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
# 使用测试环境中独立解包的 PostgreSQL 时，需解析 liburing.so.2 等动态库。
# 下行将 $LAB_ROOT/libs/usr/lib/x86_64-linux-gnu 和 $LAB_ROOT/v/bin 加入搜索路径。
pushd tests/j7
source ../ldbcprops/env.sh
popd
"$PG18_PREFIX/lib/postgresql/18/bin/postgres" --version
python3 -c 'import psycopg2'
bash tests/build.sh normal
bash tests/j7/small.sh
(cd tests/j7 && python3 report.py build/report)
~~~

全量重放另需 tests/i/manifest.json 指定的 SF1 输入、zstd、C++ 编译器、CPU 0 和 1、可写的 /dev/shm 和至少 4 GiB 空闲磁盘。请使用独立测试目录，设置好 LAB_ROOT 与 SF1_DIR。数据库文件和输入 CSV 不在源码包中。init 会创建专用测试实例，stop 会正常停库并校验数据页。原始证据随包保存，请在独立副本重放，避免覆盖测量记录。

~~~bash
cd tests/j7
bash cluster.sh init
bash cluster.sh ../i/verify_input.py
bash cluster.sh ../i/index.py
bash cluster.sh setup.py
bash cluster.sh run.py check
bash cluster.sh bench.py
bash cluster.sh stop
python3 report.py build/report
~~~

本次实测先以 J6 核心建立两个 heap 和图索引，在该专用测试库中加入 J7 的模型列、记录类型与入口并登记到核心扩展，重启至 J7 二进制后测量。控制文件版本号不变。新的完整安装脚本已在独立小图验证。归档的 J4 和 Block 样本在 tests/j4/results/paired.json 和 tests/i/results/block.csv。本报告校验仓库中留存的版本及设置，跨版本或更换测试口径需另行归档。
