# pgadj P4 · openGauss 7.0.0 单跳 Cypher 与原生图存储

本目录是独立的存储实验，针对单节点、PG 兼容模式、8 KiB 页、64 位 openGauss 7.0.0。只在独立测试实例使用。原 PostgreSQL 18 代码、构建和磁盘格式不变。此版本沿用 pgadj_p0 命名空间，但 XD 表定义、动态库与函数签名已变更。请在空测试库中配套安装，旧引用不可导入。

## P4 · EdgeRef、原生属性与多标签

[建表、属性读写、标签、关系类型和索引](P4-properties.md) · [本地 GraphCRUD 对比](results/p4/README.md)

P4 在点表和边表的原生列上读写属性，直接使用 UBTree。支持多个顶点标签、关系类型与有向单跳查询。使用当前版本的安装脚本初始化新库。

默认安装 `install.sql` 仍使用 EID。新方案在独立空库执行 `install_edgeref.sql`，使用 16 字节邻接和稳定分片路由，边表无独立 EID、序列、主键索引或 E1。两种安装共用动态库。旧版 EdgeRef 的编码已变，禁止直接替换动态库后复用旧图，请在空库重建。

[可调搬迁率与并发的 EU 短测](EdgeRef-bench.md) · [当前设计、回归与 EU 对比](P4-4.md) · [P4-0 首版历史结果](P4-0.md)

## P3 应用入口（默认 EID 安装）

使用空的专用库，`install.sql` 一并创建 pgadj 和 pgadj_p0 两个 schema。P2 的表和函数不可直接混装。已有的 P2 客户端仅用于存储测试和维护，不应与 Cypher 同时作为业务写入口。SQL 入口与 PostgreSQL 版形式一致，当前结果列仅支持 bigint，写入无 RETURN 时声明一个占位 bigint 列，结果为空集。

```sql
SELECT * FROM pgadj.cypher('lb','CREATE (v:V {kid:$k,ts:$v}) RETURN v.kid',
                            '{"k":1,"v":10}') AS t(kid bigint);
SELECT * FROM pgadj.cypher('lb','CREATE (v:V {kid:2,ts:12}) RETURN v.kid') AS t(kid bigint);
SELECT * FROM pgadj.cypher('lb',
  'MATCH (a:V {kid:$s}),(b:V {kid:$t}) MERGE (a)-[e:R]->(b) SET e.ts=$v RETURN e.ts',
  '{"s":1,"t":2,"v":42}') AS t(ts bigint);
SELECT * FROM pgadj.cypher('lb',
  'MATCH (a:V {kid:1})-[r:R]->(b:V) RETURN b.kid AS dst,r.ts AS ts ORDER BY ts DESC,dst LIMIT 20')
  AS t(dst bigint,ts bigint);
```

- 单库一张可变图。初始映射为 lb、顶点 V、关系 R（类型号 7）。pgadj_p0.graph_mapping 由管理员在空图配置，已有数据时请勿更改。kid 和 eid 为唯一键，ts 为可空 bigint。X1 的第三个字存放只读业务键副本，可由相邻顶点的 X1Ref 直接取得 kid。没有独立 VID 或反向查找索引。关系属性按 eid 分批查边表。自动 eid 由序列发放，回滚可留空洞。
- 复用 src/cypher 的词法器、GLR 语法器和 AST。P3 的绑定器与执行器针对单跳属性图。支持按 kid 匹配顶点、左右有向单跳、端点过滤、一个整数属性比较、投影、count(r)、别名排序和 LIMIT。无条件出入度使用分片计数，带属性或目标过滤时遍历计数。带排序的 LIMIT 在检查候选项时维护有界堆，不依赖物理顺序。
- 支持单点 CREATE、双端已绑定的关系 CREATE/MERGE、SET ts、WITH 保存旧值后 DELETE、DETACH DELETE。MERGE 按有向端点对加锁后重新匹配，已有平行边会全部匹配。事务隔离与 P2 的重试约定相同。当前不支持任意属性类型、实体结果、可变长度路径、完整 WITH、全图扫描、多图、完整 openCypher 或 Bolt。
- 仅对专用库管理员开放。加载进程内扩展需要与目标实例匹配的 openGauss 7.0.0 SDK。另需 **PostgreSQL 18 服务端头文件**，设置 PG18_INCLUDEDIR 或确保 pg_config 对应 18 版。仅用于语法树的独立 C 编译单元，不需要 PostgreSQL 运行实例或链接 PostgreSQL 库。Lite 的 SPI 与返回集合 ABI 位于 spi7.h 和 og7.h。
- 在新安装的空库运行 `python3 tests/cypher.py`，验证 8 个会话竞争同一个 MERGE、旧快照、错误回滚、过滤、排序、计数与删除。该脚本保留部分数据。

## P3-6 · mgbench GraphCRUD 端到端校验

环境沿用下方部署说明。构建 mgbench 前先安装 [Python 依赖](../../../benchmarks/cypher/mgbench/requirements.txt)，准备与 [UPSTREAM](../../../benchmarks/cypher/mgbench/UPSTREAM) 对应的 Memgraph tests/mgbench 目录。使用新的构建目录，旧的 Python 驱动没有 openGauss 分支。这里的命令在 ports/opengauss/p0 下执行。

```bash
export MGBENCH="$PWD/../../../build/mgbench-og"
mkdir -p "$(dirname "$MGBENCH")"
bash ../../../benchmarks/cypher/mgbench/build.sh /path/to/memgraph/tests/mgbench "$MGBENCH"
# 或用 build.sh --fetch "$MGBENCH" 从上游取固定版本
# 在已安装 P3 的独立空图上运行，PGHOST / PGPORT / PGUSER / PGDATABASE 指向该实例
python3 tests/graphcrud.py --vertices 320 --edges 3200 --distribution uniform \
    --threads 1,4 --warmup 4 --count 16
```

- 由仓库的 mgbench GraphCrud 工作负载和 Python 多进程客户端实际运行 12 个 CRUD 查询、hot 和 mix。沿用 GraphCRUD 的参数生成、屏障、重试和逐请求结果检查。单端验证不需要运行 PostgreSQL 或 Neo4j。测试不包括另一个图模型上的 Demo。
- 使用目标 openGauss 的 libpq，PQexecParams 将 Cypher 原文和 JSON 参数分别传给 pgadj.cypher。初始导入也使用 NC、EC 原始语句。时间窗口之外使用独立的存储解码器和 mgbench 的预期变更模型全量核对顶点、属性、边、双向邻接与物理引用。
- 四种分布为 uniform、supernode、powerlaw、zipfian。每次使用新库。运行器创建独立的 og-graphcrud- 结果目录，保存 plan.json、driver.log、raw/ 下逐窗口 JSON 及核对成功后的 summary.json。原始 JSON 以 pgadj 为 vendor，摘要标识 openGauss。正式计数不包含导入和预热，预热写入计入最终图。
- 这是小规模正确性运行器。串行 Cypher 导入和全量校验不适用于直接装载大图。扩大并发时需同时增加 warmup 和 count 到至少最大并发数，并留足独立写键和数据库连接数。额外的存储读接口用于时间窗口以外的核对。

## 四项能力

| 项目 | 实现 | 验证 |
|---|---|---|
| 物理引用直达 | C++ 通过 UHeapFetch 读取指定块和行指针，整个遍历使用调用语句的快照。物化遍历对每个用到的 Store 只打开一次关系，逐条返回游标在返回前关闭关系 | 8 跳环形读取、跨页和回绕，三个邻接 Store 都没有索引 |
| 记录地址稳定 | 固定宽度、非空 bigint，按 TID 和布局标志更新，RETURNING 检查实际 TID。地址变化或记录缺失会中止事务 | 每次写检查位置，每个窗口核对全部物理引用和计数 |
| 快照与回滚 | X1、XD、Dense 由 Ustore 管理，无 slot_history 和 retired_aux | 同一语句更新后读取旧邻接，模拟 XD 迁移并删除旧行，独立会话验证 REPEATABLE READ、提交、回滚、并发删点与加边、原地址复用 |
| 争用与写放大 | 比较单热点和 32 个 Dense 叶块，比较同一 XD 中相邻和分散字段。使用 Ustore 事务槽和原生 WAL | 记录 TPS、平均时延、P50/P95/P99、等待、WAL/次、UNDO 状态。每个窗口检查有无丢写、错写和地址变化 |

## 两种测试

- **可删改图**使用提供业务键的示例表 person(kid, name, x1ref) 和 edge(eid, src, dst, rel_type)。两个端点保存物理 X1Ref。对外写接口只收业务键。add_edge 的第四个参数是 0～65535 的关系类型，省略时为 1。每个 X1 内联 5 个邻接项，溢出后由 XD 承载稀疏邻接，正 EID 表示出边，负 EID 表示入边，自环占一个正值槽。超出容量时整个操作回滚。删除时从 X1、XD 和 Dense 取边号，按 EID 和端点核对并删除边，同时清除对端的邻接。三张邻接表都没有索引。
- **固定压测图**是 seed(n) 生成的有向环和一个带 32 个叶块的热点目录。仅固定图允许 replace_arc 和跨窗口缓存引用。它测量物理邻接替换，一次调用不代表双端 EC。固定图和可删改图各用一个空测试库。
- **边界**　可删改图支持 X1、四档 XD 和分片 Dense。稀疏部分上限为 94 个邻接项。每个普通分片直接存 60 项，满后可分裂或使用局部邻接树。Cypher 入口见下文。读写执行器使用 C++，存储层继续复用 P2 的 PL/pgSQL 锁协议、邻接维护和 Ustore DML。

## 稀疏邻接

插入第 6、15、31、63 条邻接时分别切换到 256、512、1024、1536B 的 XD，有效容量依次为 14、30、62、94 条。四档共享一个 Ustore 表，payload 是 STORAGE PLAIN 的一维非空 bigint 数组。标称字节数包含 32B 的布局标志、所属 X1Ref、容量、已用数量，另有数组头（本地 24B）及 Ustore 元组开销。frame(x1ref) 在同一个快照中直接读取 X1 与可选 XD，返回这个格式的数组。内联时返回的四个头字段只在内存中生成。固定压测图的 XD 仍有独立的标志和字段语义。

同档修改 XD 时保持原长度，跨档先写新 XD，再更新 X1 并删除旧 XD，整个操作和对端修改在同一事务中。X1Ref 始终不变，XDRef 不对应用提供稳定性保证。邻接无序，删除时以末项填洞。tests/transitions.py 检查每个容量边界、双向邻接、溢出回滚和删点，并在每个扩容点反复增删，逐次确认 XDRef 保持不变。可用 --cycles 指定每档循环次数。脚本结束时回滚测试数据。

删除单条边使用 delete_edge(源业务键, 目标业务键, EID)，方向、端点或边号不匹配时返回 false。删除后 94、62、30、14 档分别在 46、22、10、3 条时降至下一档。低于晋升阈值才缩容，减少反复迁移。退回内联后 XDRef 置零。旧 XD 通过 Ustore DELETE 回收，具体行槽的复用时间由内核决定。

## 部署

1. 使用独立的 openGauss 7.0.0 单节点实例，确认 Ustore 已启用、undo_zone_count 非零、连接数有足够余量。96 并发使用 96 条常驻工作连接和 1 条观察连接，建议至少留 110 个可用连接并关闭该测试实例的线程池复用。只使用空的 PG 兼容测试库。不要覆盖已有实例的同名动态库。
2. 使用与目标实例匹配的头文件、C++ 工具链和库。以实例安装用户运行，设置 GAUSSHOME、PGHOST、PGPORT、PGUSER、PGDATABASE，确保本机 gsql 和 libpq 可以非交互连接。使用测试库管理员加载进程内扩展，并读取统计视图。Python 驱动支持 libpq 连接环境变量，包括可选的 PGPASSWORD。
3. 在本目录执行下列命令。bench.py 仅依赖 Python 3.8+ 标准库和目标实例的 libpq.so。不要使用 PostgreSQL 的 libpq 代替。

```bash
set -euo pipefail
export PATH="$GAUSSHOME/bin:$PATH"
export LD_LIBRARY_PATH="$GAUSSHOME/lib:${LD_LIBRARY_PATH:-}"
: "${PGDATABASE:?select a new disposable PG-compatible database}"
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -c 'SELECT version(); SHOW sql_compatibility; SHOW block_size; SHOW enable_ustore; SHOW undo_zone_count; SHOW max_connections;'
export PG18_INCLUDEDIR="${PG18_INCLUDEDIR:-$(pg_config --includedir-server)}"
make clean
make
make install
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -f install.sql
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -f tests/smoke.sql
python3 tests/test_bench.py
python3 tests/transitions.py
python3 tests/lifecycle.py --rounds 16 --timeout 60
```

smoke.sql 必须返回 checks_passed=14 及 remaining_vertices=0。测试夹具和迁移函数在事务结束时回滚。lifecycle.py 在专用空库中运行，使用三个真实会话，要求能查看 pg_locks，能在测试表上执行普通 VACUUM。它会提交和删除测试行，并保留最后一批数据。默认 16 轮覆盖两种锁顺序、两端及提交和回滚，必须观察到阻塞。脚本逐项核对两端邻接、自环、平行边、容量回滚、过期快照写入和旧快照读取。检查旧地址时对比完整的页号和槽号，同页不同槽不计入精确复用。必须实际观察到精确复用才会报告第二个 PASS。超时请检查长事务、UNDO 回收进度和页面空间，必要时在新测试库延长等待。两个测试都要求独占空的 P0 数据集。

在另一个空库安装后，运行 `python3 tests/reclaim.py --timeout 90` 检查 XD 回收。该脚本会提交测试数据，依次验证四次升档与四次降档的旧快照和回滚，随后跨会话执行普通 VACUUM 并反复增删，直到观察到相同页号和槽号分给不同顶点。超时会报错，不能仅根据表大小判断精确复用。

在单独的空库安装后，运行 `python3 tests/migration_races.py --workers 8` 检查并发迁移。脚本需要工作连接以外的两个会话和读取 pg_locks 的权限。每次迁移先保持写事务未提交，确认其他写进程确实在等待，再提交并核对旧快照、新邻接和 XD 归属。还会验证双端同时晋升后回滚、反向写入、无关顶点并行写入、删点与迁移竞争以及相邻顶点同时删除。脚本会提交测试数据。

要跑原有微基准，先在另一个空测试库执行 install.sql，然后运行下面的命令。

```bash
python3 tests/bench.py --clients 1,32,96 --nodes 8192 --warmup 2 --seconds 10 --out p0-results.jsonl
```

bench.py 会一次性装入数据并保留结果供检查。脚本拒绝覆盖已有结果文件。重复完整测试请使用另一个新库和新结果路径。无需重新启动其他数据库。

## 可删改图示例

以下示例使用独立的空 P0 库。增删函数返回布尔值，端点缺失时返回 false，普通删除仍有关联边的顶点会抛错。detach 模式会原子删除关联边。

```sql
BEGIN;
SELECT pgadj_p0.create_person(100, 'Ada');
SELECT pgadj_p0.create_person(200, 'Lin');
SELECT pgadj_p0.add_edge(100, 200, 42);
SELECT pgadj_p0.walk(x1ref, 1) FROM pgadj_p0.person WHERE kid=100;
SELECT pgadj_p0.delete_person(200, true);
SELECT pgadj_p0.walk(x1ref, 1) IS NULL FROM pgadj_p0.person WHERE kid=100;
ROLLBACK;
```

## 引用与回收

- 每个 GraphRef 使用 bigint 的低 50 位，依次为 Store 类型 2 位、页号 32 位、RowPtr 槽号 16 位。高位保留为零，零引用表示无邻接。pgadj_p0.ref(kind, ctid) 生成引用，pos(ref) 还原 TID。没有独立 VID、Generation、映射表或自建空闲队列。业务主键由调用方提供。
- 创建和删除顶点在业务键上加事务级排他咨询锁。加边和删边按业务键顺序加共享咨询锁，锁定后再解析两个端点。按 X1Ref 顺序获取结构锁，随后按物理分片引用顺序取得写锁，再修改边表。删点读取邻居集合，按 X1Ref 顺序排他锁定自身和所有邻居，再读取当前邻接。业务键使用 bigint 咨询锁，结构锁和分片锁使用双 integer 咨询锁，保留 Store 标志以区分二者。测试库应保留这两个命名空间。
- 读者使用语句快照，不取咨询锁。可变图的写接口只接受 READ COMMITTED，保证锁等待结束后能够重新读取已提交的路由。REPEATABLE READ 可用于快照读取，写接口会拒绝固定快照并报序列化错误。单次操作按序获取锁。同一事务多次调用可能因锁升级或顺序不同而死锁，调用方需处理整个事务的重试。
- 同档 XD 修改只写 XD，迁移时切换 X1。所有原地写通过 RETURNING 检查位置，发现地址移动则中止事务。
- 删除通过普通 DELETE 移除 X1，后续 INSERT 以 RETURNING ctid 获取实际地址。Ustore 负责 UNDO、页面清理、空闲空间选择和行指针复用。旧快照仍有效时，页内空间可能先被新行使用，旧行指针仍然保留。新行的页号、槽号和复用时刻均由内核决定。测试显式运行普通 VACUUM 来推动清理，不使用表重写。
- X1Ref 只在所属图和读取它的快照中解释。内部持久邻接与业务行共同提交、回滚并受 MVCC 保护。删除后原地址可能指向另一个人，裸引用不能识别这一变化。禁止在客户端跨快照缓存可变图地址，禁止直接改表、调用内部 edit_side、跨库传递地址或执行会改变 TID 的表重写。只允许通过上述业务键函数写可删改图。低层诊断函数仅供测试库所有者使用。
- 每个邻接项占 16B。首字保留邻居的 48 位物理 TID，高 16 位存关系类型，按无符号位模式读写。peer_ref 恢复 X1Ref，arc_type 解出类型。次字保存带符号 EID，零对代表空位。
- X1 每行有 16 个 bigint，共 128B 有效载荷。前六项依次为布局标志、最小分片数、标签、写计数、XD 引用和 Dense 根引用。后面是五对邻接引用与带方向的 EID。固定图的 XD 和 Dense 分别为 1536B 和 1024B。Dense 根的 shard 为 0，第 1 至 32 个字保存叶引用。
- walk(ref,hops,route) 返回终点 X1Ref，空路径缺少下一跳时返回 NULL。默认 route=-1 先选稀疏邻接，稀疏部分为空时再选 Dense 中的首个邻接，不过滤方向。固定图可指定 0 经 XD 或 1 至 32 经 Dense 叶，只有首跳用指定路径。word(ref,idx) 按零起始字序号读取。
- 发行包开发头缺少 Ustore 内部类型，og7.h 将少量内部 ABI 声明集中管理。依据 [7.0.0 的元组布局](https://github.com/opengauss-mirror/openGauss-server/blob/2397a86f246a072012668abd83d5d5cf38edb254/src/include/access/ustore/knl_utuple.h#L144-L183) 和 [UHeapFetch](https://github.com/opengauss-mirror/openGauss-server/blob/2397a86f246a072012668abd83d5d5cf38edb254/src/gausskernel/storage/access/ustore/knl_uheap.cpp#L1096-L1156)。本地验证用 openGauss-Lite 7.0.0 build 2397a86f x86_64。编译断言不能替代跨构建 ABI 验证，其他构建需先核对符号与结构。禁止在生产实例加载。

## 如何解读结果

| case | 一次请求 | 要回答的问题 |
|---|---|---|
| walk8 | 起点引用已在客户端，8 跳加终点可见性检查 | 原生直接遍历能否正确扩展 |
| x1 | 随机替换 128B 主行中的一对引用和 EID | 小记录的同页写竞争 |
| xd | 随机替换 1536B 中相邻的计数、邻居、EID | 相邻字段写日志量 |
| xd_far | 同样的逻辑操作，实验用 EID 放在第 191 号字 | 变化范围拉大后的 WAL 差异 |
| hot1 | 所有连接写节点 1 的第一个叶块 | 单行串行化上限 |
| hot32 | 同一节点，均匀选择 32 个叶块 | 分散热点的效果 |

计时窗口前单独预热。活跃客户端每个进程独占一个长连接，其余连接保持空闲。每次调用独立自动提交，无失败重试。时延含客户端请求与响应，按微秒直方图合并。写入窗口会按记录累计已完成操作数，并用服务端返回的更新序号找出最后一次写入，逐条校验计数、目标和 EID。异常立即退出。末行应有 result=PASS 和 timed_windows=18。

- 核对 dense_leaf_pages 是否接近 32。fillfactor=20 是本次隔离叶块页面争用的实验参数。等待通过 pg_thread_wait_status 每约 200ms 采样，mean_backends 为每个状态的平均活跃后端数。
- wal_bytes_per_op 根据实例写入 LSN 差值计算，受其他写入、全页镜像和检查点影响。undo_before 和 undo_after 分别报告 gs_stat_undo() 的 curr_used_undo_size、total_undo_chain_len、max_undo_chain_len，保留数据库原单位。它们是实例状态，不能相减充当单次写入的 UNDO 字节数。
- tests/wal.sql 是可选的单事务复查。在另一个空 P0 库先提交 SELECT pgadj_p0.seed(8192)，再运行该文件。四轮按相邻、分散、分散、相邻顺序各写 1,000 次，verified 应为 1,000，随后回滚。此结果不等同于并发自动提交的日志量。

## 本地验证范围

使用 openGauss-Lite 7.0.0 build 2397a86f 的独立实例，客户端通过回环 TCP 连接。沙箱不提供 Unix 套接字，本地测试进程使用额外的监听适配层停用未使用的 Unix 监听，未修改数据库内核和存储代码。正常部署不需要适配层。验证包括本目录的读写路径和进程异常退出后的恢复，尚未进行生产负载或断电验收。

## P2-1 · Dense 物理记录与读取

Dense 继续使用同一张无索引的 Ustore 表。每行 128 个 bigint，前 8 个字为头。固定压测图的首字非负，可变图使用负数标签，第二个字为所属 X1Ref。-1 是按类型排序的目录叶，-4 是每个分支记录最大类型和子引用的目录内部节点。目录中 EID 为零的项保存类型和 Group 的 48 位 TID，其他项直接保存小类型的邻接。同一类型不能跨目录叶。只有一个独立组时，X1 可直接指向组。

- -2 表示 GROUP，头部第 3、4 字是类型和物理分片数。数据区的 64 个逻辑入口按初始物理分片数循环映射。读取时只扫描每个引用首次出现的位置。
- -3 表示 SHARD，第 3 至 8 字依次为类型、已用数量、分片序号、普通出边数、普通入边数和自环数。数据区最多容纳 60 对邻接。
- arcs(x1ref, type, direction) 在同一快照中返回稀疏及 Dense 邻接的交错数组（编码邻居、带符号 EID）。默认类型 -1 表示全部，方向 0 表示双向，1 出，-1 入。自环两种方向均可见，双向只出现一次。该诊断接口将结果物化到内存。frame 只返回稀疏部分，walk 默认取首个可见邻接。
- dense_route(x1ref,type,eid) 对稀疏类型返回 0，对目录内联类型返回 -1，其他情况返回物理分片地址。dense_refs 列出该顶点可达的 Dense 记录，供校验使用。地址不可跨快照缓存。

在安装后的空库中运行 `python3 tests/dense_layout.py`。物理布局测试会回滚全部夹具。

## P2-2 · 稀疏与 Dense 混合写入

第 95 个稀疏邻接触发晋升。计入新边后按每种关系的数量降序、类型号升序选择，整类迁移至剩余不超过 62 项。剩余部分按实际数量选择内联或最小 XD 档。两端独立决策，和边表同事务提交。X1Ref 保持不变，旧 XD 和旧目录页执行普通 Ustore DELETE，已有 GROUP 和 SHARD 保留。

小类型在目录内最多 8 项，写到第 9 项后独立成组。默认初始物理分片数按每片约 45 项向上取 2 的幂，64 个逻辑入口按 EID 混合值的低 6 位定位。单类型 95 条时默认 4 片。哈希集中在同一个逻辑桶时由局部树继续增长。删除最后一条独立组的邻接后保留组及分片，直至延迟维护或删除顶点。目录内联类型变空后立即移除。DETACH 当前物化邻接并锁定涉及的顶点，适用于规模有限的测试，受事务锁预算约束。

空库运行 `python3 tests/dense_promotion.py`。脚本会提交再删除测试顶点。物理校验从原始列独立解码每个分片和邻接，并与 edge 表、原生游标和局部度数核对。运行中断时应换用新库。

## P2-3 · 物理分片写锁和度数

调用 `create_person(kid,name,min_shards)` 可为已知热点指定创建独立 GROUP 时的最小分片数。可选 1、2、4、8、16、32、64，省略时为 1。它不会提前创建分片，也不会更改稀疏晋升阈值。建组后的物理分片数随写入变化。分片越多，初始空间开销和读度数的成本越高。

| 操作 | 顶点结构锁 | 物理分片写锁 |
|---|---|---|
| X1、XD、目录内联类型、晋升、DETACH | 排他 | 由结构锁保护整个顶点 |
| 修改已分组类型 | 共享 | 命中的分片取排他锁 |
| 快照读取 | 无 | 无 |

两端独立判定锁模式。预读只决定结构锁模式，等待后必须重新解析路由。共享锁下发现需要结构变更时中止并要求重试。常规分片更新只修改目标 SHARD 中的计数和邻接，保持 X1、XD、目录和 GROUP 不变。同分片写入串行。稀疏侧修改会短时阻塞同顶点的 Dense 写入。不同分片仍可能共享 Ustore 数据页及事务槽。

`degree_counts(x1ref, type)` 返回普通出边、普通入边、自环三个计数。省略 type 统计全部类型。按方向求度数时要加上自环数。计数使用同一快照中的稀疏邻接、目录内联项和各物理分片头，每个分片只统计一次。按类型读取命中 Dense 时跳过 XD。

在单独安装的空库运行 `python3 tests/hot_shards.py --workers 32 --shards 32`。需要额外两个连接和查看 pg_locks 的权限。测试先使写进程等待跨越晋升，再让多个进程完成写入并同时持有未提交事务，核对实际持锁、旧快照、提交和回滚结果。随后使用连续边号并发增删，检查同分片等待、混合写入冲突及 DETACH。参数 --shards 指定顶点最小分片数，--workers 不可超过它。脚本提交并保留部分测试数据。该测试验证并发正确性，不用于测量吞吐量。

## P2-4 · 分片分裂和局部 B+ 树

安装入口仍为 gsql -f install.sql，需保留同目录的 tree.sql、maintenance.sql 和 traversal.sql。写入命中已满且仍有别名的分片时，在顶点结构排他锁下按哈希的下一位分裂该分片，其他分片地址不变。低半区保留原地址，目录中最小的桶号是物理分片的序号。64 个桶不再要求使用同一模数。持共享结构锁时遇到其他事务刚刚填满分片，可在分片锁内先建立局部树，后续写入再按需分裂。

- -5 是树形式的分片头，保留度数和物理地址，第 9 字为树根。-6 是有序叶，每页 60 对邻接。-7 是内部节点，每页 40 个三元组，分别保存子树最大邻接的两个字和子页引用。
- 键顺序为出边、自环、入边，再按邻居物理地址、绝对 EID 排序。数据只在叶中出现。插入沿单条路径下降，溢出时局部拆页，必要时增加根层。删除更新沿途的分隔键并回收空页。单桶偏斜可继续增长。游标有 12 层树深保护，物化数组接口还受内存与结果长度限制。
- 在独立空库运行 `python3 tests/trees.py`。脚本故意制造极端偏斜，检查多层树、旧快照、不同方向、随机删除、引用可达性及按桶分裂。数据库中会保留测试数据。

## P2-5 · 删除和延迟降级

树内删除在分片写锁下进行。相邻叶合计不超过 40 项时可合并，内部节点合计不超过 26 个子节点时可合并。根节点仅剩一个孩子时压缩层级。剩余 40 条及以下时收回到同一个分片头，Ustore 负责树页行的版本和复用。

用独立的 READ COMMITTED 短事务执行 `SELECT pgadj_p0.maintain_dense(kid)`。参数为业务键，调用后先尝试取得生命周期共享锁和结构排他锁，再按当前快照重新判定。返回 -1 表示有冲突，稍后可重试，0 表示无须维护或顶点不存在，正数是合并分片和移除类型的次数。按业务键分批定期调用即可。安装脚本不启动后台进程，不在每次删边时等待顶点排他锁。

- 只有深度一致、可配对且合计不超过 40 条的两个哈希分片才会合并，保留创建时设定的分片下限。删除空组不受此下限约束。
- 单类型不超过 24 条，且合入后稀疏部分不超过 62 条时，整类退回稀疏存储。按需重选 X1 或 XD。最后一个类型移除后 Dense 根置零。Ustore 普通 DELETE 交还无引用记录，文件大小可能保持不变。
- 在新安装的空库执行 `python3 tests/demotion.py --timeout 90`。测试包含写入、VACUUM、REPEATABLE READ、事务回滚以及同一物理页号和槽号被不同顶点实际复用，最终保留测试数据。

可用 `python3 tests/maintain.py --passes 3 --batch-size 128 --interval 5` 对可变测试图做三轮延迟维护，每轮间隔 5 秒。脚本通过业务键分页，每个候选顶点单独提交，输出检查数、候选数、锁冲突推迟数和变更次数。并发中新出现的候选项可能留到下一轮。高频写入的顶点应选择低峰维护，未设置强制冷却时间。

## P2-6 · 遍历、诊断与恢复

`neighbors(x1ref, type, direction, peer, max_rows)` 返回 neighbor、eid、rel_type、direction。四个可选参数的默认值依次是 -1（全部类型）、0（双向）、0（全部邻居）和 -1（全部结果）。输入方向 1 代表出，-1 代表入。自环可由任一方向读到，结果方向为 0。边号为正数。peer 也是当前快照中的 X1Ref。返回顺序不保证稳定，max_rows 只限制条数，无属性排序语义。

底层 `expand` 逐条产生四字数组，遍历栈中只保留各层的行副本。持有的 Relation 在本次返回前关闭，SQL 执行器仍可能缓存返回的行。显式传入 max_rows 可以在游标内部提前停止。方向和邻居过滤会在 B+ 树中排除范围不相交的子树，只有 EID 才能直接定位单个哈希分片。旧的 arcs 仍为物化诊断接口。当前 Lite SDK 缺少 funcapi.h，og7.h 依据 2397a86f 的 FuncCallContext 和 ReturnSetInfo 补充了 ABI 声明，其他构建需重新核对。

```sql
SELECT * FROM pgadj_p0.neighbors(
    (SELECT x1ref FROM pgadj_p0.person WHERE kid=1), 7, 1, 0, 20);
SELECT pgadj_p0.scan_profile(x1ref, 7, 1)
FROM pgadj_p0.person WHERE kid=1;
```

scan_profile 接受相同参数。数组依次为结果条数、检查的邻接项数、读取 XD 数、类型目录数、GROUP 数、物理分片数、内部节点数、树叶数、最大树高和排除的子树数。它统计游标访问的逻辑记录，不包含预探测、根 X1 或实际设备 I/O。

下列测试分别在单独的空库运行。编译、配套安装及连接参数见部署部分。

- `python3 tests/tree_capacity.py` 写入同一顶点、同一类型的 4,608 条自环，超过原有 64 × 60 容量。核对全量游标、度数、物理布局和提前停止。
- `python3 tests/tree_races.py` 检查分裂、同片等待、降级提交和回滚、旧快照、方向和邻居过滤。等待期间路由从 Dense 退回稀疏时，旧的共享锁计划会返回 40001，需要重试整个事务。
- `python3 tests/dense_bench.py --clients 8 --requests 384 --distribution sequential` 检查双热点真实增边、遍历前 20 条、删边。换新库并指定 one-bucket 可将全部增删请求集中到一个逻辑桶。每个窗口请求总数相同，窗口外核对所有物理块和预期边。输出 TPS、时延分位数、WAL/次、UNDO、等待采样、分片页数及树形变化。日志量是实例级差值，运行时避免其他负载。Python 驱动用作诊断，结果不能代替独立性能机器上的吞吐测试。
- 恢复验证只在可丢弃的独立实例执行，开启 fsync 和 synchronous_commit。运行 `python3 tests/recovery.py prepare`，等待 READY。脚本保留一个未提交事务 180 秒，期间由外部测试环境异常终止该实例。准备脚本预期断连，它本身不会停止数据库。重启同一实例，确认日志完成 redo 后直接运行 `python3 tests/recovery.py verify`，中间不要重装或重置数据。四个顶点分别覆盖已提交的树增长和降级、未提交的降级和树增长。验证逻辑边、物理引用、度数、游标、布局及恢复后写入。正常超时回滚不能替代崩溃测试。
