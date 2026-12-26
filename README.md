# pgadj 0.9.0 · PostgreSQL 18 原生图索引与 Cypher

点和边存放在 PostgreSQL Heap。pgadj 使用 NODE、Relationship XD 和 Dense 三个 Store 保存邻接索引。应用现在用同一个 `pgadj.cypher()` 入口提交读写 Cypher。C 执行器根据解析树选择读写路径，返回 PostgreSQL 类型的记录。旧入口 `pgadj.cypher_native` 和 `pgadj.cypher_write` 继续可用。

[0.9 使用说明与验收结果](docs/0.9.md) · [0.9-J 写入优化与 SF1 热测](docs/0.9-J.md) · [0.9-I 属性与 Top-K 融合、49 项热测](docs/0.9-I.md) · [0.9-H 遍历优化](docs/0.9-H.md) · [0.9-G 对照](docs/0.9-G.md) · [可直接执行的验收脚本](tests/native09/run.sql)

本版用于新建的 PostgreSQL 18 实验库，没有从旧 0.8 实例原地升级的脚本。已覆盖一部分 openCypher，尚未通过全量 TCK。

[结构写并发优化与双会话验收](docs/structural-concurrency.md)（本地实验版，安装 SQL 有变化，请在新建的测试库中安装）。

[12 项 CRUD、热点写入与读取对照](benchmarks/cypher/crud/README.md)

[mgbench 上游 16 套负载、168 个模板与双库校验](benchmarks/cypher/mgbench/UPSTREAM.md)

[mgbench 对比 pgadj 与 Neo4j 的 15 项测试，支持自定义规模、并发和四种分布](benchmarks/cypher/mgbench/README.md)

## 默认构建

使用 PostgreSQL 18 的 `pg_config`、PGXS 和相应编译工具链。在新的实验实例上安装。

```bash
make
make install
```

```sql
CREATE EXTENSION pgadj;
LOAD 'pgadj';
```

每个新连接先执行 `LOAD 'pgadj'`。默认只构建和安装 C 扩展 `pgadj`，无需 `PGADJ_CORE_ONLY`、Python、PL/Python 或 AGE。建图与管理仍使用 PostgreSQL 的 SQL 和 PL/pgSQL。当前原生读写入口要求超级用户，写入要求可写的 READ COMMITTED 事务。

在[示例图](tests/native09/fixture.sql)上，下面的语句更新一个顶点并返回其顶点值。没有写入子句时沿用同一调用格式。

```sql
SELECT * FROM pgadj.cypher(
  'demo', $$MATCH (p:Person {id:$id}) SET p.name=$name RETURN p$$,
  '{"id":102,"name":"Chen"}'::jsonb
) AS t(p pgadj.vertex);
```

[与 Apache AGE 的接口对照和示例](docs/cypher-api.md) · [从建图到读写的完整 SQL](tests/release/pgadj.sql) · [无 Python 构建验收](tests/release/build.sh)

旧的 `cypher/` 和 `pgadj_cypher.control` 仅供 Git 检出中的历史实验使用，已从正式构建、安装和源码归档中移除。历史测试驱动仍可使用 Python。以下各阶段的说明记录当时的实现和测试条件。

---

# pgadj 0.8-L5 · 并发 Cypher 写入、跨页维护和在线回收

本轮在 PostgreSQL 18 上保留点边 Heap 与 NODE、Relationship XD、Dense 三个 Store。批量属性更新按日志页和 NODE 页发布。遍历后更新可在锁定并重读目标后并发提交。Dense 跨页批量编辑复用未改动的叶页。XD 和目录槽、分支、目录页及 TID 历史按安全条件再次分配。

[逐项 SF1 数据与限制](docs/L5.md) · [测试方法与七组验收](tests/l5/README.md)

本版仅用于新建的实验集群。不能把新动态库直接覆盖到已有写入历史的 L4 数据库。

---

# pgadj 0.8-L4 · Cypher 写入与 Dense 页复用

用 `pgadj.cypher_write` 直接传入参数化 Cypher 原文。图匹配和写入算子在 C 执行器内完成，受管 Heap DML 维护原生图索引。支持小事务并发、按页维护顶点 TID、单向与双向 Dense 叶页批量修改及可见性水位之后的叶页复用。仅用于 PostgreSQL 18 隔离实验库。参见[使用范围与复现步骤](tests/l4/README.md)和[两轮 SF1 热测及对照](docs/L4.md)。

---

# pgadj 0.8-L3 · 原生邻接的增量维护

单边变化按类型、方向和键定位，复制 Dense 搜索路径。在混合关系中保留无关树根。级联删除按端点批量发布路由，批量属性更新按 NODE 页发布 TID 与保留位。点和边仍在 PostgreSQL Heap。新写入的索引需配套 L3 读取器，仅用于隔离的新建实验库。参见[设计、源码对照和复现](tests/l3/README.md)与[SF1 写入和查询结果](docs/L3.md)。

---

# pgadj 0.8-L2 · 以内联字段为单位处理属性变更

固定 NODE 只保留自上次安全刷新以来一直未变的字段。修改姓名时，仍可内联读取业务 ID。已变字段由 PostgreSQL 18 Heap 按快照返回。插入、VID 复用、生成列和超出编码范围的值采用保守策略。仅供新建实验库。参见[存储协议及复现](tests/l2/README.md)和[SF1 实验报告](docs/L2.md)。

---

# pgadj 0.8-L · 固定 NODE 与 Heap MVCC

方案 C 将属性版本留在 PostgreSQL 18 Heap。顶点换根时使 NODE 内联副本失效，由绑定索引保留历史 TID，VACUUM 满足可见性条件后恢复覆盖。支持事务性新增有类型的可空顶点属性。拓扑更新仍保留独立路由版本。同图写事务串行，仅供新建测试库。参见[存储和接口](tests/l/README.md)及[方案 C 验收与 SF1 结果](docs/L.md)。

---

# pgadj 0.8-K · 受控动态图更新

在 PostgreSQL 18 的点边 Heap 上支持属性修改、点边插入删除、级联删除、MVCC 快照与显式压实。三个原生 Store 之外，引入已修改 NODE 槽的版本表和 Hash 索引。写入通过管理员 SQL API，同图的写事务排队。Cypher 仍提供只读子集。请在新建测试库中使用。参见[实现、边界与复现](tests/k/README.md)及[SF1 和写入结果](docs/K.md)。

---

# pgadj 0.8-J11 · 通用图优化器与事务换代

对相关路径计数、成员可达性和分组遍历的同页读取进行通用优化，增加列表量词与切片。提供受控的整图事务换代，保留冻结读路径。参见[完整静态只读结果](docs/J11.md)和[复现、接口及限制](tests/j11/README.md)。未实现在线增量维护或完整 Cypher 与 TCK。

---

# pgadj 0.8-J10 · 通用图查询

在 PostgreSQL 18 的纯 C 读路径上加入属性需求分析、定向查找、流式早停、双向最短路、TID 分批和有预算的模式搜索。保留点边 Heap 与三个原生 Store。SF1 的 21 项静态只读查询中，同库交替复测平均时延下降 9.7%，收益集中在 IC10、IC13。参见 [实现、限制及复现](tests/j10/README.md) 与 [逐条测试](docs/J10.md)。

---

# pgadj 0.8-J9 · 通用执行与图感知选路

固定匿名路径规范化、带成本的 CustomPath 与阶段内候选比较、TopK 堆、邻接复用和存在性集合。新增 53 项独立验收，重跑 SF1 的全部 21 条静态只读查询。见 [实现与复现](tests/j9/README.md) 和 [逐项测试报告](docs/J9.md)。

---

# pgadj 0.8-J8 · 图感知选路

在纯 C 执行器中加入有序属性扫描、反向集合展开和分组路径计数。新增 48 项小图验收，完整跑通 SF1 的 21 条静态只读查询。详见 [选路与复现](tests/j8/README.md) 和 [逐项结果](docs/J8.md)。

---

# pgadj 0.8-J7 · 21 条 SNB 只读查询

六参数 `pgadj.cypher_native` 使用 C 解析、绑定和 GraphExpandPipeline 自定义扫描。已在 SF1 上验证全部 105 组输入。当前为静态冻结图上的只读子集，多项复杂查询仍慢于 J4。详见 [运行与复现](tests/j7/README.md) 和 [逐项测试](docs/J7.md)。

---

# pgadj 0.8-J6 · GraphExpand

两参数和三参数原生入口支持单点、固定与有界变长路径。详见 [执行方式](tests/j6/README.md) 和 [九项热测](docs/J6.md)。

---

# pgadj 0.8-J5 · 原生 Cypher 单点查询

`pgadj.cypher_native` 从 AGE 派生的 C 语法树直接生成 PostgreSQL Query。J5 支持按属性等值查找顶点，曾与旧版 J4 扩展进行对比。详见 [运行示例和限制](tests/j5/README.md) 与 [SF1 对照结果](docs/J5.md)。

---

# pgadj 0.8-J4 · AGE 语义绑定与原生图索引

C 前端复用 AGE 的作用域和实体管理，将图变量、关系、属性与分组键绑定到 pgadj 元数据。现有 Python 规则和 SPI 继续生成执行计划。新旧 Binder 已在同一份 SF1 上逐条核对 33 项查询、165 组输入。详见 [完整测试报告](docs/J4.md) 与 [构建、边界和复验说明](tests/j4/README.md)。

---

# pgadj 0.8-J · AGE C 解析前端

仅安装 pgadj 即可使用 pgadj.cypher_ast。配套扩展中的查询、类型化结果和诊断入口均使用 C 解析器，继续调用已有绑定、优化和执行模块。详见 [测试报告](docs/J.md) 和 [复现说明](tests/j/README.md)。

---

# pgadj 0.8-I · V7 读侧迁移和 AGE 前端对照

SF1 静态 33 项已通过。SNB 专用绑定、原生去重扫描、双跳、分组和最短路径使用 PostgreSQL 18 与三个 Store。原版 AGE 和 V7 C 解析器仅作独立对照。实验边界、实际时延和剩余差距见 [逐项结果](docs/I.md) 与 [复现说明](tests/i/README.md)。

---

# pgadj 0.8-H · PostgreSQL 中的只读 Cypher

新增可选扩展 pgadj_cypher。服务端解析带参数的 Cypher，经图统计和候选路径选路后执行 G8 原生图算子。实验覆盖 SF1 子图 16 项。构建语句、私有测试库及使用限制见 [运行说明](tests/h/README.md)，各项时延见 [H 复测](docs/H.md)。

---

# pgadj 0.8-G8 · Dense 共页、单页直达和 NODE 属性内联

PostgreSQL 18 冻结图实验。三项 Store 结构沿用 PostgreSQL 8 KiB 页面。新布局须在建图前显式开启，使用全新独立测试库。运行 bash tests/run.sh g8 验收。

[性能与空间](docs/G8.md) · [复现说明](tests/g8/README.md) · [计时代码](tests/g8/bench.py)

---

# pgadj 0.8-G7 · 候选集最后一跳反查与 PostgreSQL 成本竞争

PostgreSQL 18 冻结图实验。顶点和边仍在 Heap，沿用三份 Store 和 G6 的属性读取方式。七参数 pgadj.bfs_candidates 可以通过 CustomPath 在正向搜索和自适应执行之间选路，保留截止层的全部并列结果。调用者按距离优先排序和截取。

- [分析报告](docs/G7.md) · [验收与复现](tests/g7/README.md) · [业务 SQL](tests/g7/queries.py)
- 在独立数据库安装实验扩展，运行 bash tests/run.sh g7 验证四个阶段。第八个参数 forward、meet、auto 只用于策略对照。
- 适用范围仍为管理员、主库和非 SERIALIZABLE 的冻结 MVCC 图。当前支持符合条件的函数扫描，通用查询改写与在线更新仍待实现。

# pgadj 0.8-G6 · 运行时属性选路与候选集遍历

PostgreSQL 18 冻结图实验。三个 Store 的文件格式保持不变。新接口须在独立实例中重新安装，业务 SQL 需显式调用。自动模式检查覆盖列、可见性、层大小、Heap 页聚集度和暂存预算。仅支持主库的非 SERIALIZABLE 快照和管理员。执行器不会自动修改任意 SQL 或 Cypher。

- [业务与拓扑结果](docs/G6.md) · [复现步骤](tests/g6/README.md) · [实际 SQL](tests/g6/queries.py)
- pgadj.expand_project 可对一批起点和多种边类型返回边属性、邻居数值和文本。
- pgadj.bfs_candidates 返回目标集合中距离最近的候选，保留截止层的所有并列结果。SQL 需自行按距离优先排序并截断。
- pgadj.bfs_project、pgadj.bfs_text 和八参数 pgadj.bfs_vertex 可使用 auto、direct 或 batch。原有 bfs_vertex 调用方式保留。
- 在隔离环境运行 bash tests/run.sh g6 即可执行新增功能验收。

# pgadj 0.8-G5 · 用 NODE 中的根 TID 批量读顶点文本

本阶段沿用三个 Store 和冻结图格式。新增 pgadj.bfs_text，一次返回两列 text 或 varchar。未指定模式时优先按 Heap 页分组，资源不足时直接按根 TID 取行。单次查询不保存跨语句的行指针。使用新安装的实验扩展。旧的查询尚不会自动转换。

- [姓名专项和纯图回归](docs/G5-tid.md) · [测试与复算](tests/g5/README.md)
- 示例为 `SELECT * FROM pgadj.bfs_text('social',15,2,'BOTH',1,'firstname','lastname');`
- 新接口验收使用 `bash tests/run.sh g5`。

# pgadj 0.8-G4 · 顶点属性内联与 Heap 访问复用

PostgreSQL 18 静态图实验扩展。点和边保留在 Heap，索引为 NODE、Relationship XD、Dense 三个独立 Store。每个图可在所有顶点标签上指定一个非键、实际存储的 bigint 属性。NODE 不扩宽，C32 与 W64 的每页容量保持 100 与 77。未增加 Node XD。请在独立新实例中安装并重建图。旧版本的安装 SQL 和元数据不能直接替换。

- [两张 SF1 子图与 G3、Neo4j Block 的逐项对照](docs/G4.md) · [复现步骤](tests/g4/README.md) · [原始验收判定](tests/g4/results/targets.csv)
- 普通库新增验收用 `bash tests/run.sh g4`。离线复算用 `OPENBLAS_NUM_THREADS=1 python3 tests/verify_g4.py`。
- 旧的四参数和六参数建图方式保持可用。五参数方式 `pgadj.create_graph_index('social','vertex','edge','C32','creationdate')` 只覆盖点属性。七参数方式可同时覆盖点和边。
- 只支持主库、非 SERIALIZABLE 的 MVCC 快照、冻结数据与管理员操作。默认关闭 VM。VM 关闭、页未全可见或请求未覆盖的 bigint 列时，按当前快照验证 Heap 根 TID，必要时跟随 HOT 链。一个读取器内惰性复用一套取行对象。
- 纯拓扑继续用 `pgadj.bfs`。下例在已有业务表上同时覆盖 type_id=1 的边创建时间和顶点创建时间。新接口第六参可选其他 bigint 列，第七参可选边属性下限。返回每个新到达 VID、最短层数及点属性，起点除外。

```sql
VACUUM (FREEZE, ANALYZE) vertex;
VACUUM (FREEZE, ANALYZE) edge;
SELECT pgadj.create_graph_index('social','vertex','edge','C32',1,'creationdate','creationdate');
SET pgadj.enable_vm = on;
SELECT * FROM pgadj.bfs_vertex('social',15,5,'BOTH',1);
SELECT pgadj.last_scan();
```

历史阶段的接口、布局和测试按当时版本保留。

## pgadj 0.8-G3 · 页内键值分区与紧凑遍历

面向 PostgreSQL 18 原生 8 KiB 页的实验扩展。点和边由两个持久化 Heap 管理。索引仍使用 NODE、Relationship XD、Dense 三个 Store。只对显式选择的一种关系和一个 bigint 属性启用覆盖。语法与 G2 一致，实验文件格式已变，必须在独立新实例中重建。历史 G2 用法见下节。

- [逐查询对照与验收](docs/G3.md) · [复现说明](tests/g3/README.md) · [目标判定](tests/g3/results/targets.csv)
- 使用 `python3 tests/verify_g3.py` 离线复算。普通构建的新增验收为 `bash tests/run.sh g3`。拓扑 SQL、诊断循环、筛选与原始物理页分别检查。
- G3 的覆盖标签为 0xc0000000 与覆盖声明做按位或。NODE 从槽头写键、从槽尾反向写属性。RXD 按方向组、Dense 按叶页分别顺序存放键和值数组。分支键保持完整。没有额外的属性页或字典。
- 覆盖组可选 64 位键，按高位到低位存邻点 16 位、EID 24 位、块号 15 位、行号 9 位。单个成员超限即回退到 16 B（C32）或 24 B（W64）的完整键。每个同页覆盖值另占 8 B。graph_status 的 covered_edge_bytes 表示宽键加值的字节数，packed_edge_bytes 表示紧凑键加值的字节数。NODE 槽容量、聚合后的 2 KiB 稀疏拓扑预算和紧凑图的物理格式保持不变。
- 精确关系类型的纯拓扑 BFS 可以直接消费合格的 8 B 键。逐项校验顺序与可见性，VM 未命中则还原完整键并按快照取行。可通过 `pgadj.last_scan()` 核对 packed_keys、direct_keys、property_decodes、edge_vm 与 edge_heap。每次发布或重建均需冻结业务表写入。尚不支持在线更新或原地升级。

## pgadj 0.8-G2 · 选择性边属性内联

点和边仍在 PostgreSQL 18 Heap。每张图可选一个关系类型的一列 bigint，在两个方向的 NODE 内联项、RXD 或 Dense 叶页随邻接键存储。关系类型之外的记录保持紧凑宽度。默认四参数接口不内联属性，点属性继续取自 Heap。使用全新的独立实验数据库，禁止直接替换旧版动态库。

```sql
-- 已有 vertex、edge。这里的 type_id = 1 表示 KNOWS。
VACUUM (FREEZE, ANALYZE) vertex;
VACUUM (FREEZE, ANALYZE) edge;
SELECT pgadj.create_graph_index('social','vertex','edge','C32',1,'creationdate');
SET pgadj.enable_vm = on;
SELECT * FROM pgadj.walk_property('social',15,'BOTH',1);
SELECT * FROM pgadj.walk_property_into('social',15,22,'OUT',1);
SELECT * FROM pgadj.bfs_min('social',15,5,'BOTH',1,1262304000000);
SELECT pgadj.last_scan();
```

- [测量与使用边界](docs/G2.md) 和 [复现说明](tests/g2/README.md)。从根目录运行 `python3 tests/verify_g2.py` 离线复核两轮实测。
- 仅在冻结绑定和当前 VM 可见性允许时直接返回。遇到未覆盖类型、SQL NULL、bigint 最小值或 VM 不可用，按原有 Heap 根 TID 和 MVCC 路径取得可见值。过滤条件是每条边的列值大于等于给定下限，先过滤再进行 BFS 去重。
- 新页标记为 0xa0000000 与属性声明的按位或，声明的高 16 位存列号，低 16 位存关系类型。紧凑图保留 D 页标记。内联边在 C32 和 W64 中分别占 24 B 和 32 B。NODE 槽宽不变，RXD 使用 2 KiB 的拓扑预算和至多 3 KiB 物理槽。Dense 内部键宽不变，带属性叶页上限分别为 336 和 252 条。
- 新增 `bash tests/run.sh g2` 覆盖构建、读取、故障与恢复。执行 `tests/g2/prepare.sh` 后可用 `bash tests/run.sh g2filter` 作真实 SF1 数据的选择性过滤验收。其余历史阶段说明按下列版本阅读。

## pgadj 0.8-G1 · SF1 点、边属性回表基线

G1 在 F3 上增加了隔离测试探针与回归数据。沿用 NODE、RXD、DENSE 三个独立 Store，不建 Node XD，不改变物理索引格式。点和边保留在 PostgreSQL Heap 中。测试代码没有注册到默认扩展 SQL 中。

- [逐项结果及测量边界](docs/G1.md)
- [复现步骤](tests/g1/README.md) 和 [验收清单](tests/g1/results/acceptance.csv)
- 在根目录运行 `python3 tests/verify_g1.py` 可重算双库热测与额外取行对照。需要 Python 3 和 NumPy。
- 该阶段保留了按根 TID 一次取得属性的基线。

## pgadj 0.8-F3 · BFS 末层验证与批量展开

PostgreSQL 18 静态图索引实验。原生内核保持不变。vertex、edge 仍是普通持久化 Heap。两个 pgadj_bind 索引的构建回调取得点、边根 TID。NODE、RXD、DENSE 是三个独立的持久化 Relation。设计原稿位于 `docs/pgadj-0.8-design.md`，冻结哈希见 `docs/E10.lock`。F3 的实现与实测见 `docs/F3.md` 和 `results/F3/`。F2 读取约束与对照见 `docs/F2.md` 和 `results/F2/`，F1 的复用约束与验收见 `docs/F1.md`、`results/F1/`，E-VM 基线见 `results/E-VM/`，D 阶段实测见 `results/D/`，历史记录在 `results/`、`results/B/`、`results/C/`。

**限隔离实验实例，使用全新数据库。** 需要管理员权限，注册数据库级 DDL 事件触发器。A、B、C、D、E-VM、F1、F2 和 F3 的扩展 SQL 均使用研发版本 0.8.0，未提供原地升级脚本或混用旧动态库的兼容性。旧库先用旧版解除图绑定，再在新实验库用业务表重建。禁止以旧版库文件直接替换新版。

## 在全新临时实例复测

需要 Linux、Bash、cc、binutils、Python 3.10+、psycopg2、PostgreSQL 18 与同版本开发头文件。使用 Debian 安装布局、8 KiB 页、131072 块每段。以下脚本各自复制 lib 和 share 到项目 build 下的短路径，新建 Unix socket 隔离实例，并在退出时删除该临时实例。请以普通用户串行执行。需要支持稀疏文件的文件系统。故障注入只应用于脚本创建的临时库。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export LC_ALL=C
bash tests/run.sh normal
bash tests/run.sh lab
bash tests/run.sh node
bash tests/run.sh rxd
bash tests/run.sh dense
bash tests/run.sh degree
bash tests/run.sh wide
bash tests/run.sh vm
bash tests/run.sh vmbench
bash tests/run.sh vmcoverage
bash tests/run.sh f1
bash tests/run.sh f2
bash tests/run.sh f3
```

- f3 验证末层合批、顺序、可见性与故障回滚，跨 VM 页的测试夹具额外占用约 256 MiB。运行 `python3 tests/verify_f3.py` 离线复算结果。
- f2 使用两种布局检查定向读取、槽边界、混合路由和 40 个异常路径。运行 `python3 tests/verify_f2.py` 离线复算性能数据。
- f1 使用测试构建验证非零初始游标、跨类型复用、方向、深度、平行边、自环及可见性切换。输出 `build/f1.json`。
- normal 不含故障注入符号，执行 A11、B11、C07。输出 `build/normal.json`。
- lab 在测试二进制中启用 A 阶段控制页布局，复测 A01–A10、A12。输出 `build/passed.json`。
- node 使用同一测试编译选项，执行 B01–B10。输出 `build/node.json`。仅在 B01 中打开限定向量的稀疏分段夹具。
- rxd 执行 C01–C06、C08–C11。输出 `build/rxd.json`。C04 使用独立测试池与四个真实连接。
- dense 在有测试入口的构建中执行 D01–D03、D05–D07、D09，输出 `build/dense.json`。
- degree 使用普通构建和 C32 执行 D04、D08。生成 1000004 个顶点、1200064 条边，输出 `build/degree.json`。此组使用磁盘上的 Heap 与索引，建议至少预留 1 GiB 可用空间。保护监控在可用空间低于 50 MiB 时取消测试语句。
- wide 在独立临时库中使用 W64 重复相同的 D04、D08 负载，记录为 D10，输出 `build/wide.json`。
- 脚本对新建实例执行立即停机、WAL 恢复和离线校验。以退出码为准，失败时看 `build/progress.json` 和 `build/last-server.log`。
- 已附 PGXS Makefile，验收采用 `tests/build.sh` 和私有 PostgreSQL 18.7 安装目录。测试不会写入系统 PostgreSQL 目录。
- 仅核对发布包中的记录与散列时，运行 `python3 tests/verify_vm.py`。它不连接数据库，不重跑用例。`tests/verify.py`、`tests/verify_b.py`、`tests/verify_c.py` 和 `tests/verify_d.py` 仅检查历史记录。

## 冻结图上的 VM 实验

本版保留 D 的页格式与写入保护。`pgadj.enable_vm` 默认关闭，选择使用时请在同一个后端设置。点与边根 TID 按各自 Relation 的可见性映射独立检查，逻辑上的业务行回表次数在 `pgadj.last_scan()` 中分别计为 `vertex_heap` 和 `edge_heap`。`vertex_vm` 和 `edge_vm` 是跳过回表的根数，`checks` 与 `edge_heap` 同义。所有路径仍会访问绑定元数据与图索引页。实验只支持主库的管理员和普通 MVCC 快照，拒绝 Serializable 及 RLS 表。调用方的原始语句快照还需能看见已锁定的同一冻结代。

```sql
-- 在下文的 social 图上，解除绑定之前运行。VACUUM 每条语句单独提交。
VACUUM vertex;
VACUUM edge;
SET pgadj.enable_vm=on;
SELECT * FROM pgadj.walk('social',1,'OUT',3);
SELECT pgadj.last_scan();
SELECT * FROM pgadj.walk_into('social',1,3011,'OUT',3);
SELECT pgadj.degree('social',1,'OUT',3);
SELECT * FROM pgadj.bfs('social',1,6,'OUT',3);
SELECT pgadj.last_scan();
RESET pgadj.enable_vm;
```

- `walk` 和 `walk_into` 返回 neighbor、eid、type_id、dir。`degree` 逐边计数，不读取物理记录数作为答案。`common` 和 `has_edge` 同样支持开关。`expand`、`expand_into` 保留精确 CTID 回表路径。返回 ID 表示边的端点键，不代表读取了目标顶点属性。
- `bfs` 返回起点以外每个可达点的 VID 和最小跳数。方向为 OUT、IN 或 BOTH，可选单类型，允许 0–64 跳。每个顶点在自己的可见性检查完成后才输出，包括最后一层。位图与队列占用约 8.125 × max_vid 字节，超过 work_mem 或单次分配上限则拒绝。SQL 结果集仍单独使用 tuplestore。
- 打开 VM 仍要求原始图绑定、当前签名、文件身份、两张表的 ALWAYS 写保护与有效快照。没有支持属性 INCLUDE、在线写入、行锁语义、非 HOT 版本维护、任意权限角色或备库。SQL 函数不能代替 SELECT FOR UPDATE。实验包只适用于隔离测试库，勿对旧数据库原地换库文件。
- `tests/vm.py` 覆盖 VM 部分命中、HOT 和 VACUUM、精确 CTID、两会话、重启与图代问题。`tests/vmbench.py` 和 `tests/vmcoverage.py` 分别做完整可见与分档可见的同 SQL 热测。都用普通构建，需 PostgreSQL 18 的 pg_visibility 扩展。`results/E-VM` 含 E-VM 阶段原始结果。`python3 tests/verify_vm.py` 只离线核对数据和散列。

## SQL 示例

适用于已经安装当前扩展文件的新实验库。

```sql
CREATE EXTENSION pgadj;
CREATE TABLE vertex(vid bigint PRIMARY KEY, label_id integer NOT NULL, prop text);
CREATE TABLE edge(eid bigint PRIMARY KEY, src bigint NOT NULL REFERENCES vertex,
                  dst bigint NOT NULL REFERENCES vertex, type_id integer NOT NULL);
INSERT INTO vertex SELECT i,1,i::text FROM generate_series(1,3532) i;
INSERT INTO edge SELECT i,1,i+1,CASE WHEN i<=30 THEN 1 WHEN i=31 THEN 2 ELSE 3 END
  FROM generate_series(1,3531) i;
SELECT pgadj.create_graph_index('social','vertex','edge','W64');
SELECT pgadj.graph_status('social');
SELECT pgadj.address(1,'W64');
SELECT pgadj.node('social',1) - 'edges';
SELECT * FROM pgadj.expand('social',1,'OUT',2);
SELECT count(*) FROM pgadj.expand('social',1,'OUT',3);
SELECT pgadj.last_scan();
SELECT * FROM pgadj.expand_into('social',1,3011,'OUT',3);
SELECT pgadj.last_scan();
SELECT pgadj.has_edge('social',1,3011,'OUT',3);
SELECT pgadj.dense_info('social',1,3);
SELECT * FROM pgadj.common('social',1,2,3,'OUT','auto');
SET pgadj.dense_fill='70';
SELECT prop FROM vertex WHERE ctid=(pgadj.node('social',1)->>'visible_tid')::tid;
SELECT pgadj.rebuild_graph('social','C32');
SELECT pgadj.drop_graph_index('social');
DROP EXTENSION pgadj;
```

`pgadj.node` 返回用于验收的 JSONB，包括页号、槽号、标签、根 TID、当前可见 TID 与有序物理邻接。有效范围内的空槽或超过图高水位的可表示 VID 返回 NULL。越界或发现身份错误时抛出异常。`expand` 返回按方向和可选类型筛选后的行。自环物理写 IN、OUT 两项，BOTH 只取 OUT。平行边保留独立 EID。读取时先查 Dense 目录，再定位剩余稀疏组，只对匹配的方向与类型按快照回表。诊断函数 node 限制为 65536 项，超过时用 expand 或 dense_info。CTID 仅可在同一快照和受保护的布局中使用。

## 遍历和观测接口

- `pgadj.expand(g,vid,direction,kind)` 从每个目标组的 first_leaf 开始，沿 next 扫描。`expand_into(g,vid,target,direction,kind)` 从根下探，并继续读取下一页中所有相同邻居。二者返回邻居、EID、类型、方向、根 TID 与快照可见的 TID。默认 BOTH，省略类型则访问所有类型。`has_edge` 签名与 expand_into 相同，在首条可见匹配后结束。
- `pgadj.common(g,left_vid,right_vid,kind,direction,strategy)` 在同一类型、同一方向上求交。方向取 OUT 或 IN。merge 归并两个有序流。seek 扫描较小流，对每个不同邻居定位较大流。auto 在两组物理基数之比不小于单叶容量时采用 seek。返回 neighbor、left_count、right_count，后两列乘积给出保留平行边重数的组合数。基数只用于选路，每项仍核对 Heap 可见性。
- `pgadj.last_scan()` 在同一后端、上一次成功的展开或求交后调用。字段 directories、branches、leaves 为 Dense 逻辑页访问次数。checks 为边 Heap 可见性检查数。probes 为目标定位次数。result_spilled 与 result_bytes 来自 PostgreSQL tuplestore。cursor_bytes 是单个 C 游标结构大小，未包含目录、结果集、排序或共享缓冲。`dense_info(g,vid,kind)` 独立递归核验完整上界、子页、链路与物理记录数，会清除上次计数，不用于热路径计时。
- 本版 SQL 返回集合采用 PostgreSQL 的物化 SRF。图遍历游标按页处理，结果集超过 work_mem 可落盘。外层 LIMIT 不能令已物化的展开提前结束。存在性检查请使用 has_edge。

## 物理与事务约束

- 普通版接受 C32、W64，默认 C32。必须具备独立即时唯一的 VID、EID 约束或等价索引，点表和边表必须是两张不同的永久 Heap。保留主键和外键索引。建图按列名识别键，其他列由业务表维护。检查端点存在性。
- ID 必须为正数。label_id 范围 1–65535，type_id 范围 1–32767。C32 接受至 2³²−1，W64 的 EID 至正 bigint 最大值，VID 仍受 PG 物理块号限制。静态构建保护条件为 `max_vid <= 65536 + 4 × 顶点数`，异常跨度需先映射内部编号。`address` 只测寻址算术。
- 128 B 页头后，每槽 80 或 104 B。第一页数据从块 1 开始，VID 0 保留。每页末尾 16 B 独立位图存槽有效位，复用原有尾部空闲区。8–15 字节保留给点版本，16–23 和 24–31 分别为 RXD 与 Dense 引用。块 0 描述布局、高水位和关系身份。NODE 元页 nentries 记录顶点 Heap OID，数据页 nentries 记录页首 VID，owner 校验顶点 Heap OID。所有页面使用 PostgreSQL 缓冲区、内容锁和 Generic WAL。
- 每次整图构建写入未发布的新 Relation，失败由事务中止回收。已发布图使用 ALWAYS 触发器和 DDL 保护冻结写入。紧凑图第四条物理邻接使稀疏集合整体外置，启用属性时则按实际字节数判断。点、边根由 table_index_build_scan 提供，访问时统一调用 table_index_fetch_tuple 追踪 HOT 链并复核业务键。尚无多版本在线维护、规划器扫描路径或 Cypher。
- 主库崩溃后若存在未发布文件，先 CHECKPOINT，再在无其他客户端的默认表空间实验库使用 `SELECT * FROM pgadj.recover_unpublished()` 预览。需要管理员、数据校验和、READ COMMITTED，并会锁定注册表和 pg_class。显式 true 会复核后通过 RelationDropStorage 安排提交时回收。A 控制布局需要双维护页，D 要求五个成员完整可验证、同图同代同事务且已中止，核验三个 Store 的长度、每个数据页头及页校验和。缺少任何证明、构建过早中断、非默认表空间或超过 100000 个事务的候选均保留，不自动清理。未验证备库和逻辑备份恢复。

## 阶段 D 的物理约定（不带属性的紧凑图）

- 新代页头的 stage 为 `0x080d0001`，拒绝用 C 格式打开。端点排序使用 PostgreSQL tuplesort，键顺序为 owner、type_dir、neighbor、eid、根 TID。排序临时键按网络字节序编码，持久化整数使用集群本机字节序。排序受 work_mem 限制，每个顶点最多缓存 512 条原始键，超出后使用 PostgreSQL BufFile 顺序暂存。分组描述符按类型方向数增长，上限为 65534。先物化子页并与排序输入逐项复核，再发布 NODE 引用。
- 128 B 页头，8064 B 载荷。RXD 与小 Dense 目录共用 9 档分配器，每页只用一种宽度。元页 count 保存数据页数。槽页 count 表示宽度，owner 表示槽数，nentries 与 reserved 分别保存分配和隔离位图。空闲提示只在构建器中存在，冷提示按页重新核验。引用由 block、slot、generation 组成，宽度分别为 4、2、2 B。
- RXD 槽头 16 B，分组目录项 8 B，组内按邻居、EID、TID 排列。超出 2048 B 时按类型合并两个方向的编码大小，最大类型整体迁出，并列选较小的类型 ID。剩余至多三条则保留 Inline。目录项 24 B，小目录最多容纳 84 个方向组。超过此值写入目录根和有序目录叶，每个目录叶最多 336 项，根按各叶的最大类型方向键寻址。
- 每个 Dense 方向组有独立的局部 B+Tree。C32 与 W64 单叶容量分别为 504 和 336 条，内部页最多分别容纳 336 和 252 个完整上界及子块号。叶和内部页头的 reserved 字段分别复用为 next 与 level。首次超过满叶容量时均衡拆页。多页组按目标填充率均匀分配，避免末页过空。`SET pgadj.dense_fill='90'` 在构建或重建时生效，默认为 90，合法范围 50–100。目标填充率不改变单叶物理容量。
- 离线批量构建连续写叶，再自底向上构造内部页。先检查叶链和根遍历的一致性，再与排序输入逐项核对。支持冻结代整体重建和回收。未开放在线 DML、在已发布树上局部分裂、DFREE 单页复用或多版本更新。
- 已发布代仅可整图替换与回收。分配、旧读者屏障、槽代递增和回绕隔离通过独立测试池验证。测试使用元页重量级锁串行保护分配与退休，注入接近上限的代号。没有给已发布图开放单槽释放或业务增量写入口。

## 代码入口

| 路径 | 职责 |
|---|---|
| src/storage/node.c | 寻址、编解码、构建回调、双向 Inline、快照可见性、测试故障 |
| src/storage/rxd.c | 端点排序、稀疏和稠密归属、编码、分组过滤 |
| src/storage/pool.c | 单尺寸级页面、分配位图、槽代保护及通用页面身份检查 |
| src/storage/dense.c | 批量构树、大小目录、全量核验、叶链和定点游标 |
| src/storage/scan.c | SQL、Heap 可见性、单向及双游标遍历、访问计数 |
| src/storage/page.c | 统一页头、物理身份、Generic WAL、受限回收 |
| src/storage/store.c | 私有 Table AM，拒绝常规行扫描，处理维护回调 |
| src/access/binding.c | 两个 Index AM 绑定，控制构建和静态写保护 |
| sql/pgadj--0.8.0.sql | 目录、锁、依赖、构建、重建、检查与展开接口 |
| tests/accept.py、normal.py、node.py、rxd.py、dense.py、degree.py | 隔离实例、会话、计数、恢复与页级回归 |

0.8-E 尚余版本链、属性覆盖、权限、TID 复用和在线更新等验证。
