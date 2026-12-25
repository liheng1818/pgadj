# pgadj 0.8-L · 固定 NODE 与可失效覆盖

开发基线为 585d4be。L 保持 8 KiB 页和 C32 80 B、W64 104 B 槽宽。存储元数据、拓扑记录和 SQL 定义发生了变化，开发版安装号仍为 0.8.0。请在新建的 PostgreSQL 18 实验库安装，不要在 K 版库上直接替换共享库。旧库没有原地迁移脚本。

## 1　实际接口

管理员使用 READ COMMITTED。示例基于 tests/k/supply.py 的图模型。

~~~sql
BEGIN;
SELECT pgadj.add_vertex_property('supply', 'Asset', 'city', 'text');
SELECT pgadj.mutate('supply', 'vset', ARRAY[1]::bigint[], 'city', '上海');
COMMIT;

SELECT * FROM pgadj.cypher_native(
  'supply',
  'MATCH (n:Asset {code:1}) RETURN n.city',
  '{}'::text[], '{}'::bigint[], '{}'::text[], '{}'::text[]
) AS x(city text);

SELECT pgadj.node('supply', 1)->'cover_invalid';
SELECT pgadj.vertex_tid('supply', 1);
VACUUM (INDEX_CLEANUP ON) assets;
~~~

新增的属性是实际的可空 Heap 列，支持 text、integer、bigint 和 boolean。Cypher 的整数结果声明为 bigint。函数通过预先计算新表结构签名保留原有 DDL 校验，修改模型和加列在一个事务内完成。新增列不参与覆盖，不重写 NODE，不影响已有属性候选集。仅允许一个图内尚未使用的逻辑属性名和物理列名。新增字段需要受管 DDL 独占锁，适合低频模式扩展。常规更新用 vset 和物理列名，SQL NULL 清除值。这里没有实现任意无模式键或 Cypher 写语法。

## 2　存储协议

1. 顶点属性变化不会生成 slot_history 行。绑定 AM 通过 aminsert 接收非 HOT 的新根。HOT 没有新根，覆盖列被绑定为索引列，未改变这些列的 HOT 更新可以沿 Heap 链定位。
2. 非 HOT 更新先向既有顶点绑定索引追加 24 B 的旧定位记录，每页 336 条。内容为 VID、前一条序号、旧 TID 和对齐字节。随后将固定 NODE 的根改成新的候选 TID。页内偏移的高位专用于失效标记，进入 Heap AM 前清除。失效期间原 8 B 标量覆盖区改存历史序号，NULL 标记和文本尾部都不可用。写入由 Generic WAL 保护。回滚可留下标记和不可见候选。
3. 属性读取先用候选根按调用者快照查 Heap，核对 VID 和标签。遇到未提交、回滚、跨页旧根等情况才重读槽并按序号回溯。根截断或被其他行复用不能使错误值通过。可见性由 PostgreSQL 判定。读取路径不需要新增 B-tree、属性版本表或第四个图 Store。
4. 干净槽保留原覆盖规则。固定标量和 XD 尾部候选使用原有 NULL、文本长度、溢出编码。只有具有相应布局和可见性证明的候选才可直接返回。原有两个字符串共享 32 字节，按配置顺序能放下才内联。脏槽整体回表，暂未实现按字段独立失效或基于访问频率的动态重排。纯拓扑读取以快照中的成员资格和路由为准，跳过失效的属性候选。
5. 拓扑变化仍沿用 PostgreSQL 的 slot_history 和 Hash 索引，行内容压缩为删除标记、标签和路由，必要时含内联边。该表不再复制属性或根 TID。边变化仍可能重排整个端点。动态插入点的成员资格也会经过该表。这一轮优化只消除属性更新引起的版本表查找。
6. 顶点索引的 amvacuumcleanup 逐页检查未处理的历史记录。以条件式 ShareLock 避开并发写事务，一次最多一页历史，冲突时跳过。仅在根和记录身份复核、找到当前活行、对应 Heap 页 VM 全可见、发布前槽位未变化时，才恢复正确的覆盖值、清除脏标记和写回根。旧快照、繁忙写者、关闭索引清理等可推迟恢复。失败期间仍能按快照读 Heap。
7. 清理进度只减少后续检查。绑定索引历史页在当前图代内追加，不在线重用。显式 pgadj.compact 重建可回收文件空间。长时间更新仍有空间和长历史链成本。写入沿用 K 的同图串行、受控管理员和主库限制。未覆盖复制、任意 DDL、完整 Cypher/TCK 或长期高并发验证。

## 3　验收和复现

在干净副本中运行。测试脚本会覆盖当前副本 tests/l/results 内同名证据。需要 PostgreSQL 18 的独立安装树和服务端头文件，Python 3 与 psycopg2，C/C++ 编译器，Linux 的 taskset 与 CPU 0、1。PG18_PREFIX 指向包含 lib/postgresql/18 和 share/postgresql/18 的 usr 目录。请使用普通系统账户运行，PG18 目录须尚未安装 pgadj。PGXS 可用 make PGADJ_CORE_ONLY=1 with_llvm=no 编译。归档报告只需 Python 3 和 Pandoc 即可复算，无需数据库。

~~~bash
# 仓库根目录，PG18_PREFIX、PG18_INCLUDE 已设置并导出
bash tests/build.sh normal
export L_LIB="$PWD/build/pgadj.so"
cd tests/l
python3 -B report.py build/recomputed
for t in smoke layers mvcc fault snapshot fields coverage mixed wide
do
  bash small.sh "$t" | tee "results/$t.log"
done
# 另用 585d4be 的源码和同一编译参数构建 K_LIB
# K_BASE 为该源码目录，K_LIB 和 L_LIB 为两个绝对路径
export K_BASE K_LIB L_LIB
bash paired.sh L1 K1 K2 L2 K3 L3 L4 K4
~~~

|脚本|新增验收|
|---|---|
|snapshot|L1–L5，跨页换根、老快照、恢复覆盖、回滚、350 次回滚跨日志页|
|fields|L6–L8，四种字段、事务性加列、12,800 字节、缩短、置空与压实|
|coverage|L9–L11，直接与批量取点、自动选路、BFS、UTF-8 溢出、空串和 NULL|
|mixed|L12–L14，回滚插入、VID 复用、级联删除、并发 VACUUM|
|wide|L15，W64 的 76/77 与 153/154 两组跨页边界、属性换根和邻接稳定性|
|paired|每版 4 个全新实例，每阶段 2 个查询，每个查询 14 次，核对答案、计划与文件增长|
|old_snapshot|SF1 修改 9,892 个 Person 后核对新旧快照、原始 105 个参数实例及清理结果|

完整规模需另外提供与 tests/i/manifest.json 匹配的数据目录 SF1_DIR 和足够的单独磁盘空间。测试沿用 K 的装载程序，使用 build 下的测试实例和独立 Unix 套接字。以下从 tests/l 运行，K 与 L 分别使用不同的全新工作副本，先后执行。服务停止后才可移除临时集群。K 的 7 个输出 bench.json、plans.json.gz、storage.json、source.log、properties.json、bench.log、checksums.txt 在 L 的 results 目录中以 k- 前缀归档。

~~~bash
# L 副本
unset K_RECHECK_LIB L_EXTENSION_ROOT
bash sf1.sh
bash build/cluster.sh old_snapshot.py | tee results/old.log
bash build/cluster.sh stop
cp results/checksums.txt results/checksums-visibility.txt

# 另一份新副本，在 tests/l 中调用 K 库和 K 的 SQL 安装脚本
L_EXTENSION_ROOT="$K_BASE" K_RECHECK_LIB="$K_LIB" bash sf1.sh
bash build/cluster.sh stop
~~~

归档包含原始读延迟、计划与专项数据。校验脚本对照 tests/i 的 Neo4j 答案摘要，未重新计时 Neo4j。SF1 的属性更新仅检验旧视图的完整答案，新视图对全量 TID 和三个姓名查询做独立检查。
