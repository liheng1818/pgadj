# pgadj 0.8-K · 受控动态图

基线为 J11 的 73fc748。点与边保存在 PostgreSQL 18 Heap，沿用原生图读取管线和三个 Store。K 系列是开发快照，安装脚本版本仍为 0.8.0。请使用新建测试数据库和全新扩展，不要原地替换旧数据库中的共享库。未提供旧版 SQL 迁移。

## 范围与验收

|阶段|新增行为|复现或结果|
|---|---|---|
|K1|点属性原位 HOT 路径，必要时换根|smoke、VU1–VU6|
|K2|边属性 HOT 与新 TID 分流|smoke、EU1|
|K3|重新生成 NODE 热值、短字符串、空值和超长回表|layers、VU3–VU6|
|K4|双向更新边时间侧列，按类型判断覆盖|smoke、layers、EU2–EU6|
|K5|插入、按 EID 删边，支持自环和平行边|smoke、ED1–ED6|
|K6|对受影响端点重排，合并 Dense 叶、单页直达、降级、显式压实|layers、ED4–ED6|
|K7|预留 VID、插入点、拒绝悬空边与普通非孤点删除、级联删除|layers、mvcc、VD1–VD6|
|K8|快照、回滚、保存点、VACUUM、提交和未提交时强停恢复|mvcc、fault、post|
|K9|同图写入排队、并发读和 25 组客户端负载|mvcc、mixed、批次 1–10,000|
|K10|原始与加图后各 21 条读取、24 项双库更新删除、改动槽遍历成本|bench、recheck、pg24、neo24、recycle、report|

## 调用示例

管理员使用 READ COMMITTED，以下针对 smoke.py 中的 supply 图。prop 是物理列名，val 由 PostgreSQL 转换到目标类型，NULL 表示 SQL NULL。一个语句中的重复键只命中一次，缺失键不计数。仅 vset、eset 报告实际 HOT 行数。不得通过该接口改变 VID、EID、端点和类型。

~~~sql
BEGIN;
SELECT pgadj.mutate('supply','vset',ARRAY[1]::bigint[],'t','上海');
SELECT pgadj.mutate('supply','eset',ARRAY[1]::bigint[],'val','900');
SELECT pgadj.mutate('supply','edelete',ARRAY[1]::bigint[]);
CREATE TEMP TABLE incoming (LIKE flows) ON COMMIT DROP;
INSERT INTO incoming(eid,src,dst,type_id,val) VALUES(801,1,11,23,123);
SELECT pgadj.mutate('supply','einsert',NULL,NULL,NULL,'incoming');
SELECT pgadj.detach_delete('supply',ARRAY[1]::bigint[]);
ROLLBACK;
~~~

vinsert 和 einsert 接受本会话临时表，列名和类型与目标表匹配。显式分配主键，调用方负责序列同步。vdelete 仅对无邻边顶点生效。增加 VID 空间用 pgadj.reserve_vertices('supply',1400)，压实用 pgadj.compact('supply')。两者需要独占锁和重建空间，保留图模型与现有容量。VID 跨度受稠密度保护限制，大量删除后应先检查最大预留 VID 不超过 65536 + 4 × 存活点数，预留容量大于零时需有存活点。不要用检查函数中的建库计数推算实时行数。

## 事务与边界

- 通过 pgadj.mutate 调用 C 和 SPI 执行集合 DML。绑定 AM 捕获新根，HOT 无新根时复用 Heap 链。DELETE 使用 RETURNING 收集键。普通直接 DML 仍由冻结保护拦截。级联与重建由 PL/pgSQL 协调。Cypher 只读，尚未实现写语法。
- 边变化按端点分组，在内存解码并重排整个受影响端点的邻接，复用构建器和发布前回读验证。新 XD 槽、Dense 页与元页由共享缓冲区及 Generic WAL 维护。不会原地改旧快照可见的邻接。
- NODE 尾部的一位仅表示该槽可能有新版本。写入在锁内设置该位，读者先复制页面再释放页锁，按当前快照查 pgadj.slot_history，Hash 以 VID 定位，再校验 generation 和 VID。无可见行时回退原槽。取消事务可能留下提示位和不可达页。故障后可能有一个未发布全零尾页，后续扩展可复用。版本表是额外的物理关系，有空间和查询代价。
- 普通 VACUUM 清理版本表和 Heap 的过期版本。只有显式压实会替换整个图代，回收旧 XD、Dense 数据页并移除旧标记。没有在线空闲页回收器。
- 使用事务级 advisory lock 串行化同一图的写者，读者支持已验收的快照方式。当前仅面向可信管理员、受保护的普通 Heap、无额外用户触发器或规则、无 RLS。不要直接修改内部关系。未验收复制、主备切换、任意并发 DDL、无限制大批量、长时间压力或生产级容灾。

## 离线复核

在解压目录执行，使用 Python 3 和 pandoc。SHA256SUMS 只覆盖包内文件。生成报告不启动数据库。

~~~bash
sha256sum --check --quiet SHA256SUMS
cd pgadj-k/tests/k
python3 -B report.py ../../../recomputed
~~~

## 重放测试

开发者需要 PostgreSQL 18 完整开发环境、C/C++、psycopg2、Neo4j Python 驱动、兼容的 JDK、zstd、pandoc 和 SF1 原始数据。二进制包和原始数据未附带。先备份结果或在新副本执行。脚本以 Debian 风格的干净 PostgreSQL 安装为模板，使用本地端口 5950、5961，需 CPU 0、1 和可写 /dev/shm。Neo4j 绑定回环 7764，实验关闭认证，仅在隔离测试机运行。每库预留至少 6 GiB 磁盘，按顺序运行。PGXS 可用 make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no 构建。

~~~bash
set -euo pipefail
export PG18_PREFIX=/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
export SF1_DIR=/path/to/sf1
export NEO4J_HOME=/path/to/neo4j
export LAB_ROOT=/path/to/lab
bash tests/build.sh normal
cd tests/k
mkdir -p build results
ln -s "$SF1_DIR" neo/input
bash neo/run.sh
# 在同一环境的其他终端执行 bash neo/run.sh start，等待 Bolt 就绪。
(cd neo && taskset -c 0,1 python3 neo_check.py) | tee results/neo-check.log
taskset -c 0,1 python3 neo24.py | tee results/neo24.log
taskset -c 0,1 python3 mixed.py neo | tee results/neo-mixed.log
bash neo/run.sh stop
for m in smoke layers mvcc fault recycle; do
  bash small.sh "$m" | tee "results/$m.log"
done
bash cluster.sh init
bash cluster.sh ../i/verify_input.py
bash cluster.sh index_k.py
bash cluster.sh setup.py
bash cluster.sh attributes.py
bash cluster.sh restart
bash cluster.sh bench.py | tee results/bench.log
bash cluster.sh pg24.py load
bash cluster.sh bench.py aug | tee results/aug.log
bash cluster.sh recheck.py | tee results/recheck.log
bash cluster.sh restart
bash cluster.sh pg24.py run | tee results/pg24.log
bash cluster.sh mixed.py pg | tee results/pg-mixed.log
bash cluster.sh restart
bash cluster.sh post.py | tee results/post.log
bash cluster.sh stop
cp results/checksums.txt results/checksums-writes.txt
python3 -B report.py build/report
~~~

本次存档在最终修复后另建独立实例重测未写入的 SF1，并单独保存其离线校验。上面是一次性重放顺序。如需两套独立离线校验，请在另一份新副本中单独执行到 bench.py 后停止，保留两次 checksums 文件。切勿在已完成写入的同一实例上重复加载。
