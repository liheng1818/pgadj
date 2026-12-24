# pgadj 0.8-J8 · 运行时图感知选路

基线为 J7 的 3619549。使用原有 pgadj.cypher_native 六参数重载，在 GraphExpandPipeline 内部选路。无新增 SQL API，扩展版本仍为 0.8.0。完整源码在 pgadj-j8/，核心差异为 J8-engine.patch，测试口径和逐项数据在 docs/J8.md。只使用静态冻结图，不能用于生产更新或并发认证。

## 计划选择与安全边界

- gx_frontier.inc 在 WITH 的输入到达后建立起点 VID 与出现次数的映射。输入少于 8 行、携带不同的上下文、额外限制不满足或内存预算不足时保留原有展开。最多均匀抽取 8 个源点估算展开工作量。代价为边数近似，样本也计入耗时和边数。对于多标签及度数偏斜，采样误差可能较大。
- OrderedPropertyExpand 针对有边界的整数首排序键，读取相反方向的邻接并探测起点集合。根据估算设置 128 至 16,384 个属性候选的试探窗口。所有次排序键沿用原始 Cypher 比较，严格越过第 K 个主键值才能提前停止。预算不足会清空试探阶段的所有 TopK 行。
- ReverseKeyExpand 和 ReverseSetExpand 在相邻模式共用中间顶点时，从有键约束或 IN 集合约束的一端展开。先检查反向首段实际边数，超过前向估算一半且超过 32 条或超出内存预算时退回常规展开。保留端点标签、关系 EID、原始谓词、输入重复次数和后续模式。
- EdgePropertyFilter 针对单一类型、有方向的关系值范围，按实际起点集合筛选。它最多试探 524,288 个候选，只有扫描完整且符合预算才把候选送入聚合。属性路径使用 src/storage/range.inc 的 PostgreSQL 索引扫描和当前快照。对每种物理标签或边类型分别调用 predicate_implied_by，无法证明部分索引覆盖时不用该索引。
- gx_reduce.inc 复用前一阶段按顶点分组的结果，流式计算 OPTIONAL MATCH 的非 DISTINCT 顶点计数。多段路径共用一组游标。只有前缀类型与后续类型不重合时才按中间 VID 在内存预算内基数排序，避免丢失边唯一性信息。每批上限 262,144 条，保留平行边和零匹配组。
- gx_bind.inc 与 gx_match.inc 可从短的已绑定 IN 列表起步，还能在标签候选的可见 heap 行上检查标量文本常量。gx_stage.inc 比较排序前缀再决定是否读取非排序列。三个 Store 布局和原有 VM/TID 规则保持不变。
- 目前各规则都在一个 CustomScan 内运行。外层 CustomPath 沿用入口的成本和行数先验。执行仍按阶段物化，尚无通用磁盘溢写，原有内存保护和 128 层限制继续生效。测试只验证随仓库提供的查询及新增小图语义。

### 诊断开关

~~~sql
LOAD 'pgadj';
SET pgadj.enable_vm = on;
SET pgadj.enable_frontier_paths = on;
SET pgadj.enable_trail_batch = on;
~~~

最后两个开关默认为 on。关闭 enable_frontier_paths 走原有展开规则，保留 J8 计数器与同库全部索引。关闭 enable_trail_batch 只禁用按中间 VID 排序的分组计数方式。使用 EXPLAIN (ANALYZE, TIMING OFF) 查看候选量、实际展开、试探回退、批数和分组计数。请在独立测试库以管理员身份运行。

## 验收与复现

新增 48 个小图用例，均在 tests/j8/accept.py 中。I 组验证 7 个范围扫描与并列边界，J/K 组分别验证 5 个绑定键和 4 个集合反向遍历，L 组覆盖 8 个关系属性用例，M 组覆盖 9 个可选路径计数，N 组验证 4 个批处理边界，O 组验证 6 个起点与投影优化，P 组包含 5 个预算、索引变更和小输入回退。A–H 保留 J7 原有 51 项。results/ 中保留各阶段的日志、开关对照和原始样本。

离线生成报告只需 Python 3 和 pandoc，先进入 pgadj-j8/tests/j8 运行 python3 report.py build/report。统计会校验 21 个原始模板、105 份计划、逐组答案摘要、批次顺序和复用基线。CSV 中 case 为从 0 开始的编号，报告按第 1 至 5 组展示。

以下命令用于从源码重跑。使用本次测试时的原始 SF1 文件与相同的 J7 建库方式，额外执行 attributes.py 恢复 J4 两个部分属性索引。原始数据和服务器安装不随包提供。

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
pushd tests/j8
source ../ldbcprops/env.sh
popd
"$PG18_PREFIX/lib/postgresql/18/bin/postgres" --version
python3 -c 'import psycopg2'
bash tests/build.sh normal
bash tests/j8/small.sh
(cd tests/j8 && python3 report.py build/report)
~~~

全量重放另需 tests/i/manifest.json 指定的 SF1 输入、zstd、C++ 编译器、CPU 0 和 1、可写的 /dev/shm 和至少 4 GiB 空闲磁盘。请使用独立测试目录，设置好 LAB_ROOT 与 SF1_DIR。数据库文件和输入 CSV 不在源码包中。init 会创建专用测试实例，stop 会正常停库并校验数据页。原始证据随包保存，请在独立副本重放，避免覆盖测量记录。

~~~bash
cd tests/j8
bash cluster.sh init
bash cluster.sh ../i/verify_input.py
bash cluster.sh ../i/index.py
bash cluster.sh setup.py
bash cluster.sh attributes.py
bash cluster.sh run.py check
bash cluster.sh paired.py
bash cluster.sh trail.py
bash cluster.sh bench.py
bash cluster.sh stop
python3 report.py build/report
~~~
