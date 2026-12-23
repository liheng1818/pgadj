# pgadj 0.8 原生图索引设计与开发验收规范

**设计稿 v1.0　·　PostgreSQL 18　·　面向扩展开发、数据库内核与测试工程师**

> 点、边和完整属性以 PostgreSQL Heap 为准。给定内部 VID，执行器用一次算术定位找到点的物理版本入口和该点的邻接入口。小邻接集合保留在节点页，超出后使用独立的稀疏或稠密存储。所有可见性判断遵守 PostgreSQL 快照。

**文档边界**　这是 0.8 的开发基线。当前可复查的代码版本为 0.7.9-E10。下列对象名、格式号、API、锁协议与 DDL 均为设计，现状、输入数据和历史测量在第 11 节单独说明。0.8 的端到端性能需按第 13 节实测。

**阅读顺序**　评审先读 01、03 和 14。实现布局读 04–07，查询与事务读 08–10，模型和验收读 11–13。每项决策和用例均有独立编号。

## 01　决策与开发起点

### 1.1 设计决策

| ID | 决策 | 理由与约束 |
|---|---|---|
| ADR-01 | 两张普通业务表、一个逻辑图索引 | 单张 vertex、一张 edge。业务主键、外键和属性索引继续由 PostgreSQL 管理。跨表维护需要两个入口。 |
| ADR-02 | 三个独立的物理数据 Store | Node、Rel XD、Dense 每个拥有独立的 Relation 和主分支。附属元数据、维护索引和约束索引另计。Node XD 暂不创建。 |
| ADR-03 | PostgreSQL 管理所有物理页 | 首版支持标准 8 KiB 构建。每页使用标准页头、Buffer Manager 和 WAL。默认每段 1 GiB。禁止直接拼文件路径写盘。 |
| ADR-04 | 固定槽只放在 Node Store | 顶点信息与邻接入口同槽，VID 不经过中间映射。单调紧凑分配，允许小空洞。超稀疏业务 ID 走入口属性索引。 |
| ADR-05 | 按字节选择 Inline、XD 与 Dense | Sparse 与 Dense 可在同一顶点共存。迁移单位为某顶点的整个关系类型，方向在组内拆分。 |
| ADR-06 | Dense 支持顺序扩展与指定邻居定位 | 目录保存 first leaf 和 root。完整遍历直接读首叶，定点查询走本组有序树。 |
| ADR-07 | 可见性优先于覆盖 | TID 定位、可见性检查和读取投影值分开。先实现无属性覆盖版本，随后独立测量点、边覆盖。 |
| ADR-08 | 分阶段证明可维护性 | 先证明跨表对象、失效和重建路径，再做离线构建与读优化。未通过恢复和并发验收前禁止承诺在线写入。 |

### 1.2 第一项开发任务

先建一个只有两个顶点、一条边的 PostgreSQL 18 扩展原型。通过目录创建三个独立的数据 Relation，分别在两个 Heap 上建立维护入口。证明任一端修改、事务回滚、崩溃、单边重建、删除依赖对象后，执行器只会读取一致的一代，或者明确回退。验收见 A01–A05。此阶段无需先实现 Cypher 或局部 B+Tree。

**最主要的未决风险是跨两个 Heap 的索引维护。** PostgreSQL 的一条 `pg_index` 记录只能指向一个 `indrelid`。两个 AM 回调如何协作、物理对象由谁持有、普通维护命令如何处理，必须用实机原型证明。若失败，暂用两套独立直达索引做对照，单独报告两次寻址的代价，不能把它计作统一 X1 通过验收。

### 1.3 不变式

1. 任一已发布、可用的图代都能从受约束的点、边行重建，删除图索引不能删除业务数据。
2. 每个可见点由 VID 唯一标识。每个可见边版本在源端 OUT 和目标端 IN 各有一个入口，指向同一个边根 TID。自环和并行边遵守第 8 节。
3. 一个顶点上的同一关系类型在同一发布版本只归属一处。不能同时从 Sparse 与 Dense 返回重复的物理版本。
4. 任何跳过 Heap 的结果都需证明字段已覆盖、索引版本正确、权限满足且快照允许。任何不确定的可见性回到 Heap。
5. 新页面完全初始化并满足 WAL 顺序后才能发布引用。旧页面在读者离开、引用清除之前禁止复用。
6. 所有加法、乘法、块号转换都先检查边界。发现损坏必须报错，禁止将坏页、越界地址或过期引用当成空邻接。

## 02　业务模型与访问接口

### 2.1 两张业务表

以下 SQL 描述讨论用的最小模型。真实部署可使用类型化列。可变属性使用 JSONB 只是示例。用大整数保留外部接口，索引内部依据已校验的范围选择 C32 或 W64。

```sql
CREATE TABLE vertex (
    vid bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    label_id integer NOT NULL CHECK (label_id BETWEEN 1 AND 65535),
    business_id bigint NOT NULL,
    created_at timestamptz,
    props jsonb,
    UNIQUE (label_id, business_id)
);

CREATE TABLE edge (
    eid bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    src bigint NOT NULL REFERENCES vertex(vid),
    dst bigint NOT NULL REFERENCES vertex(vid),
    type_id integer NOT NULL CHECK (type_id BETWEEN 1 AND 32767),
    created_at timestamptz,
    props jsonb
);
```

VID、EID 由内部生成，禁止普通写入者修改或复用。示例中的主键只保证当前唯一性，不能阻止删除后重用、序列重置或显式覆盖 ID。完整实现还要限制重设序列、导入显式 ID 与更新标识，受控批量导入检查高水位。外键保留默认即时检查，不支持依赖延期外键绕过端点验证。删除仍被引用的顶点会被拒绝。边端点更新要处理旧、新两个物理版本。按需为外键维护添加普通索引，报告其空间与写入成本。

**标识分工**　`business_id` 用于业务选择，`vid` 用于邻接寻址，`eid` 区分平行边，`Heap TID` 只在所属 Heap 的当前物理代内有效。对外返回稳定业务 ID 或逻辑 ID。不把用户看到的 `ctid` 作为永久地址。保留主键 B-tree 直至独立证明唯一性、FK、并发冲突和规划器依赖可由新实现承担。

### 2.2 用户与扩展的接口边界

首版目标通过扩展函数注册图。下段展示约定的签名和参数，尚不可直接执行。优先使用 `regclass`、列名解析得到的 `attnum` 以及系统目录类型信息，拒绝未校验的动态 SQL。

```sql
SELECT pgadj.create_graph_index(
  'social', 'public.vertex'::regclass, 'public.edge'::regclass,
  '{"vertex":["vid","label_id"],"edge":["src","dst","eid","type_id"],
    "layout":"C32","sparse_budget":2048,
    "vertex_include":[],"edge_include":[]}'::jsonb
);
SELECT * FROM pgadj.graph_status('social');
SELECT * FROM pgadj.check_graph('social', 'full');
SELECT pgadj.rebuild_graph('social');
SELECT pgadj.drop_graph_index('social');
```

`CREATE GRAPH INDEX` 是未来语法目标。原生 PostgreSQL 18 不直接接受该语法。Cypher 前端只负责解析、类型解析与语义绑定。生成逻辑 Expand、Filter、Distinct、TopK 和 Path 节点，再由 pgadj 成本模型和执行层选择路径。AGE 只作为词法、语法参考，不要求使用 AGE 存储或执行器。

### 2.3 建议的能力边界

| 阶段 | 开放范围 | 未满足条件时的处理 |
|---|---|---|
| 静态原型 | 普通持久化 Heap、单图单对表、单标签、单库、受控写入冻结、离线构建 | 缺少可靠写屏障则拒绝开放读路径。禁止用“数据大概没变”代替屏障。 |
| 动态原型 | 先支持普通 INSERT、UPDATE、DELETE、COPY 和普通 VACUUM | 未支持的维护命令必须阻止、使图安全失效或走完整重建。 |
| 后续扩展 | 分区、多标签、跨表映射、在线构建、Node XD、动态并发优化 | 独立格式与兼容性验收。临时表、unlogged、外表、逻辑复制订阅端重建另行验证。 |

## 03　物理对象、所有权与生命周期

### 3.1 一个图对象如何绑定两张 Heap

```text
                    graph_id + generation
                /             |             \
    vertex Heap            graph registry            edge Heap
        |                   /    |    \                  |
   vertex AM  -------->  NODE   RXD   DENSE  <------  edge AM
                           |     |      |
                   main fork   main   main
                   VID slots   slots  directories and leaves
```

| 对象 | 管理职责 | 数据内容 |
|---|---|---|
| 扩展元数据表 | 注册图、状态、布局和代际依赖 | graph_id、generation、owner、Heap/维护索引/各 Store OID、列签名、状态、格式摘要 |
| Vertex 维护索引 | 绑定 vertex，接收点版本和点 VACUUM 回调 | 本索引元页及额外点版本记录。主 TID 保存在 Node。 |
| Edge 维护索引 | 绑定 edge，接收边版本和边 VACUUM 回调 | 本索引元页。邻接数据由三个 Store 共同承担。 |
| NODE | 点、边两个入口按字段所有权协同更新 | Block 0 元页，后续全为固定节点页。 |
| RXD | Edge AM 分配稀疏槽 | 元页、按尺寸分级的槽页、分配提示。 |
| DENSE | Edge AM 管理大关系组 | 元页、共享目录、目录扩展页、内部页、叶页与空闲页。 |

**对象数量要计全。** 三个 Store 仅指三种主要图数据区。上述候选实现还需要两个绑定普通 Heap 的真实维护索引、扩展目录及约束索引。两个索引均正式登记所有键列和覆盖依赖列。Vertex AM 只改 Vertex X1，Edge AM 只改 Relationship X1。两者在同一节点页上必须串行取得内容独占锁并保留对方字段，禁止将旧槽快照整槽写回。

### 3.2 如何让 PostgreSQL 管理自定义页

优先做专用内部 Table AM 原型，通过受控 DDL 创建正式的附属 Relation。采用合法的表访问方法生命周期接口初始化和删除物理存储，图执行器持有 Relation 句柄访问自定义页。普通 Heap、普通 SQL 表扫描和一般 Heap VACUUM 不能将这些页面当成 Heap 元组。内部对象放在受限 schema，撤销直接访问，普通扫描、写入、重写和维护入口要明确实现或拒绝。

A 阶段逐项验证 `TableAmRoutine` 必需回调、`relation_set_new_filelocator`、size/estimate、复制与截断、autovacuum、ANALYZE、备份导出和错误处理。不能以一块裸文件配一行自造 `pg_class` 记录代替正式 AM。若扩展方式无法可靠拦截物理重写或完成生命周期管理，保留静态原型，评估独立内核改动并记录决策，禁止静默降级为不受管文件。

每个图保存 Heap OID、当前物理标识、依赖列编号/类型、两索引 OID、Store OID 和单调 generation。建立真实的对象依赖并验证 DROP 行为。OID 作为本库查找键，物理标识仅用于检测改写，逻辑恢复后重新注册。不要把文件名或永久 OID 放入每条边。

**静态原型的写屏障**　最小实现由专用测试会话在只读基准期间持有两个 Heap 的 SHARE 锁，先排空写入并在锁内完成构建校验与全部查询。构建到持锁之间不能留出放行写入的窗口，图不得在锁释放后继续作为可写库索引使用。原型可以在同一长事务内构建和测试后回滚，或只对隔离只读副本开放。进入持久 READY 前必须验证失效与维护机制，不能仅靠会话约定。

### 3.3 状态机

```text
NEW -> BUILDING -> VERIFYING -> READY -> DROPPING
           |            |          |
           +------------+------> INVALID -> REBUILDING
                                  ^             |
                                  +-------------+
REBUILDING -> VERIFYING -> READY(new generation)
```

- 建图或离线重建时，先按固定顺序锁定两个 Heap，阻断写入与冲突 DDL。等在途写结束后建立一致快照，使用 PostgreSQL 的索引构建回调处理 HOT 根与仍需保留的版本。构建前旧快照未排空时按 `indcheckxmin` 及建图快照边界拒绝使用新图。
- 所有页写入新一代，校验完成后在同一事务中切换注册信息。发布前不可被规划器选中。事务失败保留旧代或不可用状态。旧代由锁和引用保护，最后一个读者退出后交由 PostgreSQL 删除。
- `BeginCustomScan` 重新打开并检查两个 Heap、两个索引的就绪与有效标志、物理标识、布局和代号，注册计划依赖与 relcache 失效。旧 prepared plan 不能沿用缓存块号。长事务不可只相信其旧目录快照。
- 若尚未输出，可在权限与快照等价时切换到预先准备的关系路径，否则报错要求重新规划。中途发现损坏立即终止，禁止拼接两条路径的部分结果。

### 3.4 DDL 与故障边界

| 操作 | 首版策略 | 验收依据 |
|---|---|---|
| 单独重建维护索引、REINDEX TABLE/DATABASE | 未进入协调建图时，AM 构建入口拒绝私自覆盖共享 Store。提供整图重建。 | 任一端索引文件更换后，旧代不可继续被使用。 |
| TRUNCATE、CLUSTER、VACUUM FULL、改列类型、存储迁移 | 先通过依赖、锁、物理标识与 DDL 验证防止失配，首版拒绝不支持的操作或先注销图再重建。 | 新 Heap 永远不会经旧 TID 取值。 |
| DROP 图或业务表 | 图删除只清理维护对象。业务表删除由依赖控制 RESTRICT/CASCADE，检查回滚。 | 无悬空依赖、无孤立文件、无误删。 |
| 物理备份与备库 | 使用持久化受管 Relation，实际执行基础备份、WAL 重放与重启验证。 | 校验和、图代、双向边与 Heap 扫描一致。 |
| pg_dump 与恢复 | 逻辑导出业务表和图定义，排除派生页面。数据、约束和扩展就绪后重新建图，验证工具如何处理内部对象。 | 新 OID、新 TID 下结果一致。不能预设默认 pg_dump 自动识别内部对象。 |

## 04　文件、分段与公共页格式

### 4.1 文件隔离

以默认表空间为例，下表文件号纯属示例。PostgreSQL 用 relfilenumber 标识一组物理文件。一个 Relation 的 main fork 在默认配置下按 131,072 个 8 KiB 块分段。第零段没有 `.0`。一个图的三种存储各自从块 0 开始编号。

```text
$PGDATA/base/<db_oid>/
  20000   20000.1   20000_fsm   20000_vm      vertex Heap
  20001   20001.1   20001_fsm   20001_vm      edge Heap
  29000   29001                               AM metadata + version storage
  30000   30000.1   30000.2                   NODE
  30001   30001.1                             RXD
  30002   30002.1   30002.2   30002.3         DENSE
```

Store 可以独立增长。在 RXD 已写满数个分段后，NODE 的下一块仍属于节点页。DENSE 内目录、内部页和叶页都由指针访问，可混合分配。单文件混排本身可行，但先预留 NODE、后追加动态区的布局无法无限延长固定槽区。首版不预留整个未来 VID 空间。

PostgreSQL 18 普通扩展无法登记新的 `_xd`、`_dense` fork。保留内核的 main、fsm、vm、init 语义。代码通过 `Relation`、`ReadBuffer`、关系扩展接口和 Buffer 锁访问页面。只在排障和测试中显示文件分段，热路径不计算或打开操作系统文件名。

### 4.2 寻址公式与测试向量

```text
usable       = BLCKSZ - 128
per_page     = floor(usable / record_bytes)
blk          = 1 + floor(vid / per_page)
slot         = vid mod per_page
page_offset  = 128 + slot * record_bytes
seg          = floor(blk / RELSEG_SIZE)
in_seg       = blk mod RELSEG_SIZE
file_offset  = in_seg * BLCKSZ + page_offset
```

VID 按非负值计算，业务分配从 1 开始，槽 0 作为保留空槽。`blk` 必须在 `MaxBlockNumber` 以内，转换前用宽整数检查。空槽不代表图损坏，已发布边引用的应存在端点找不到时须检查快照、约束和完整性。新 VID 超过当前高水位时在扩展锁下成批初始化中间页。异常跨度在写入前拒绝或要求重新映射内部编号，防止一次业务 ID 输入导致数百万空页。

| 格式 | VID | 逻辑块 | 槽 | 段号 | 段内块 | 页内偏移 B |
|---|---:|---:|---:|---:|---:|---:|
| C32 | 99 | 1 | 99 | 0 | 1 | 8048 |
| C32 | 100 | 2 | 0 | 0 | 2 | 128 |
| C32 | 13,107,099 | 131071 | 99 | 0 | 131071 | 8048 |
| C32 | 13,107,100 | 131072 | 0 | 1 | 0 | 128 |
| C32 | 13,500,045 | 135001 | 45 | 1 | 3929 | 3728 |
| W64 | 10,092,467 | 131072 | 0 | 1 | 0 | 128 |
| W64 | 13,500,045 | 175326 | 20 | 1 | 44254 | 2208 |

例如，C32 的 VID 13,500,045 进入 `30000.1` 的第 3929 块，第 45 槽，记录起始字节为 32,190,096。块号与槽号从 0 计。W64 扩展逻辑 ID 的取值范围，物理容量仍受单 Relation 块号和磁盘约束。

### 4.3 统一页头草案

下表为格式 v1 的候选字节规范，偏移从 0 开始。所有固定宽整数按同集群本机字节序编码，字段用定宽类型与显式读写函数。禁止把带编译器填充、指针、Datum 或 C 位域的结构直接持久化。编译期校验尺寸和偏移。版本或构建参数不匹配时拒绝打开并要求重建。

| 偏移 | 大小 B | 字段 | 约束 |
|---|---:|---|---|
| 0 | 24 | PageHeaderData | 标准 PG18 页头，含 LSN、校验信息和上下界 |
| 24 | 4 | magic | 建议常量 `0x50474138`，在测试中检查字节序 |
| 28 | 2 | format_version | 预定 1，禁止用 E10 页直接打开 |
| 30 | 1 + 1 | store_kind、page_kind | Store 与页型组合必须合法 |
| 32 | 8 | generation | 与注册代一致 |
| 40 | 8 | owner | 所属 VID 或图内对象标识，共享页逐槽验 owner |
| 48 | 4 + 4 | flags、count | 解释由页型确定，不能越过页容量 |
| 56 | 72 | kind_specific | 链接、边界、尺寸级、位图或布局信息 |
| 128 | 8064 | data | 固定记录、槽数组、目录或有序项 |

`PageInit` 后使用专用页访问函数，元页、固定页和槽页的有效字节必须与 `pd_lower/pd_upper/pd_special` 对齐。基准实现把整个自定义数据区视为已用，`pd_lower = pd_upper = pd_special = BLCKSZ`，清零未用区域，不调用假设标准行指针数组的 Heap 函数。后续若用标准槽页须相应改版。任何声明为空洞的区域不能放有效内容，尤其在 Generic WAL 和整页镜像恢复时。

各 Store 的块 0 存 `graph_id、generation、kind、format、BLCKSZ、layout_id、record_width、key_width、coverage_hash、allocation_hints`。主注册信息是发布依据，分配提示可扫描重建。Store 初始化写入相同图标识与代号。加载时交叉检查页型、长度、代号、owner、有效位与引用域。

## 05　Node Store 与顶点版本

### 5.1 两套基础布局

| 区域 | C32 偏移与字节 | W64 偏移与字节 | 含义 |
|---|---|---|---|
| Vertex X1 | 0–15，16B | 0–15，16B | 根 TID 6B，label_id 2B，额外版本引用 8B |
| Relationship X1 头 | 16–31，16B | 16–31，16B | RXD 引用 8B，Dense 目录引用 8B |
| 邻接载荷 | 32–79，48B | 32–103，72B | 最多三条无覆盖边，或外置稀疏摘要 |
| 每槽合计 | **80B** | **104B** | 每页 100 或 77 槽，分别余 64B、56B |

`GraphRef` 编为 `block:u32、slot:u16、generation:u16`。块 0 专用于元数据，全零表示无引用。引用域由所在字段决定，不保存文件名。页号、槽号、有效位、槽代与 owner 均应匹配。16 位槽代发生回绕时先隔离槽，直至整代重建。槽代用于发现过期引用，不能替代锁与延迟回收。

**格式选择**　C32 只接受可用 32 位无符号范围内的 ID，并仍受 SQL 类型、TID 和物理块限制。W64 接受正 bigint 范围，避免 ID 截断。建图预检查，写入越界原子失败，显式重建切换。首次 SF1 静态主测采用 C32，W64 是独立的布局对照。上表 80B 不能同时容纳三条 24B 宽边。

### 5.2 边编码和路由

| 基础字段 | C32 | W64 |
|---|---:|---:|
| neighbor_vid | 4B | 8B |
| eid | 4B | 8B |
| edge_root_tid | 6B | 6B |
| type_dir | 2B | 2B |
| 合计 | 16B | 24B |

`type_dir = (type_id << 1) | dir`，OUT 为 0、IN 为 1，type_id 为 1–32767。0 标识空记录。固定区按序紧密放置，剩余槽清零。TID 通过 `ItemPointer` 接口编解码。初版 XD 和 Dense 仍保留基础编码，目录重复类型便于校验。压缩另测。

| RXDRef | DenseRef | 邻接载荷含义 | 查询 |
|---|---|---|---|
| 空 | 空 | 0 至 3 条 Inline | 只检查本槽 |
| 有 | 空 | 全部稀疏项在一个 XD 槽 | 依据摘要和目录定位分组 |
| 空 | 有 | 少量稀疏项 Inline，其余类型在 Dense | 核对类型归属后读对应入口 |
| 有 | 有 | Sparse 在 XD，Dense 为外置目录 | 指定类型只扫描归属区，无类型约束合并两区 |

稀疏数据只在 Inline 与 RXD 中择一放置。切换到 RXD 后一次迁出全部稀疏项。Dense 类型由精确目录判定，若存在 Dense，先查目录，再匹配残留稀疏类型。后续可缓存负向过滤摘要，只能有假阳性。属性覆盖改变单条长度时按真实字节数计算 Inline 容量，不能默认还能放三条。

### 5.3 点版本与 Node XD

非 HOT 更新可能让同一 VID 同时拥有多个索引根 TID。首条记录保留在 X1，其他记录经 8B 引用指向 Vertex 维护索引中的版本槽。每个额外版本包含 owner VID、根 TID、标签、同版覆盖值、下一引用。版本槽使用专用页型，限制链长扫描，超限回退同快照关系路径或报错，绝不截断。VACUUM 仅按回调移除根，主槽移除时原子提升一个存活项，保留其余版本和关系头。标签、覆盖值必须跟随版本。

Node XD 的用途是将未来多标签和额外覆盖字段放入可变长记录。0.8 基础版不分配此 Store。未覆盖属性通过可见 Heap 版本及 TOAST 读取。若启用 Node XD，需增加每版本独立引用、空值与长度格式，更新格式号并重建。在既有 16B Vertex X1 内不能同时塞入两个 8B 引用及 TID。

## 06　Relationship XD 与分组迁移

### 6.1 单页槽池

每个 RXD 页只采用一种容量。页型区放 `class、nslots、allocated_bitmap、next_hint` 等。空闲提示按 class 查找候选块，加独占锁复查位图。耗尽后申请新页。空页只有在全部旧引用安全解除后才可换级。块 0 的提示可失效，正确性依据是页内状态和完整引用核验。

| 槽宽 B | 128 | 192 | 256 | 384 | 512 | 768 | 1024 | 1536 | 2048 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 每页槽数 | 63 | 42 | 31 | 21 | 15 | 10 | 7 | 5 | 3 |
| 剩余 B | 0 | 0 | 128 | 0 | 384 | 384 | 896 | 384 | 1920 |

`offset = 128 + slot * slot_bytes`，从最小可容纳的级别分配。2048B 每页只能放 3 槽，尾部余 1920B。可比较 2016B × 4 的替代等级和实测迁移成本，不能只看额定上限。4096B 仅为模拟敏感性参数，若实装应比较 4032B × 2。

### 6.2 槽内字节规范

```text
0..15       owner_vid:u64, generation:u16, groups:u16, nitems:u16, used:u16
16..        group[groups] sorted by type_dir
group       type_dir:u16, offset:u16, count:u16, stride:u16
payload     sorted edge arrays, then unused zeroed bytes
```

offset 相对槽起点，stride 取自布局描述。先检查 `16 + 8 × groups ≤ used ≤ slot_bytes`，再以宽整数验证所有分组范围、非重叠、元素和、类型与邻居顺序。按 `(neighbor_vid,eid,root_tid)` 排序。类型组少时线性查找，其他情况二分。仅在执行器要求全局顺序时合并多个有序流。

### 6.3 迁移决策

```text
bytes(S) = 16 + 8 * count(nonempty type_dir groups)
              + sum(group.count * group.stride)
while bytes(S) > sparse_budget:
    t = largest combined OUT + IN encoded type, tie by smaller type_id
    move every version of t for this VID to Dense
    recompute bytes(S)
if remaining payload fits X1: inline it
else: store it in the smallest fitting RXD class
```

初始预算为 2048B。已在 Dense 的类型继续写入已有组。迁移一个关系类型只作用于当前 VID，另一端可独立选择布局。活动期不按每次删除立即降级，首版只在整图重建时重新计算。没有持续追加的 Base + Delta 合并层。

**算例**　W64 下，单向 KNOWS 30 条、WORK_AT 1 条、LIKES 100 条。`16 + 3×8 + 131×24 = 3184B`。LIKES 迁出后剩余 `16 + 2×8 + 31×24 = 776B`，分配 1024B 槽。查询 WORK_AT 可从目录取出一条边，避免扫描其他类型。静态构建按最终分布决策，在线增量布局可能因历史插入顺序不同而有所差异。

## 07　Dense Store 与两种访问路径

### 7.1 目录、内部页与叶页

每个顶点通过 `DenseRef` 指向自己的目录。一个类型在本顶点整体进入 Dense，目录按 `type_dir` 建条目，每个非空方向独立存储。反向入口的另一端可以仍在 Inline。参考 Neo4j 多根有序存储的局部性，首版自行实现按组组织的局部 B+Tree，不为每组创建 PostgreSQL 索引对象。

| 页型 | 内容与布置 | 寻址 |
|---|---|---|
| DDIR_SLOT | 小目录共页，槽头 16B 与 RXD 一致地存 owner、代号、项数及长度等。24B 一项。 | `DenseRef.block + slot`，精确二分类型 |
| DDIR_ROOT / DDIR_LEAF | 大目录有序扩展。根内存各子页最大 type_dir 与 child block，各 4B。叶内每项 24B。 | 8064B 可容纳 1008 个根项或 336 个叶项。最大 65534 种 type_dir 可用两层容纳，分裂维持非根页最低占用。 |
| DINTERNAL | 每项包含完整上界与子块。C32 候选 24B，W64 候选 32B，包含补齐空间。 | 选择第一个上界不小于目标的分支，末路可用正无穷哨兵 |
| DLEAF | 相同 type_dir 的有序边数组，页型区记录 owner、type_dir、next 与代际校验信息。 | 按 first_leaf 遍历，按 root 搜索，末页 next 为空 |
| DFREE | 待复用空闲块，记录回收状态与页代 | 可达性与安全回收均验证后方可重用 |

`DenseRef` 的非零块对应共享槽或大目录根，由页型区分。根页用槽 0，校验 owner 与代。目录项为 `type_dir:u32、root:u32、first_leaf:u32、last_leaf:u32、nphysical:u64`。0 块表示无子页。仅一叶时 root、first 和 last 相同。nphysical 包括尚未清理的条目，只能用于计划估算。不能用它代替快照下的 count。

C32 上界键由两个 4B ID 和 6B 根 TID 构成，W64 用两个 8B ID 和 6B TID。比较器逐字段比较 TID 的块号与偏移，不能用有填充的内存比较。内部项再含标志与 4B 子块，显式补齐至对应宽度。首版只维护 next 单向叶链，last 用于尾部检查，反向关系由独立 IN 组支持。

| 每项宽度 | 16B | 24B | 32B | 40B |
|---|---:|---:|---:|---:|
| 理论满叶容量 | 504 | 336 | 252 | 201 |
| 100,000 条的理论最少叶页 | 199 | 298 | 397 | 498 |

实际容量取决于填充率、版本与覆盖。静态构建先测 90% 目标填充率，并与 70% 比较页分裂和占用。数值为实验参数。

### 7.2 算子访问

- **Expand All**　从 first_leaf 沿 next 批量取边，解析 type_dir 后跳过不相关组。已知方向组无需从树根下探。
- **Expand Into**　以 `(neighbor, −∞, −∞)` 做 lower_bound，检查所有相同邻居直到键改变。处理同一邻居跨页、平行边、多版本。EXISTS 在第一个可见匹配上结束。
- **双游标**　同序邻接可用归并求交，度数悬殊时用小组扫描加大组 seek。先验证可见性再决定是否去重。匹配结果包含边时保留匹配重数。
- **BOTH**　合并 IN、OUT。自环的两个入口按同一可见边去重一次。两个相反方向但不同 EID 的边仍然是两条边。

**端到端寻址示例**　若 C32 的 VID 13,500,045 存有 RXDRef(150000, 5, 12)，先取 NODE 的块 135001 槽 45，再取 RXD 的块 150000。该块在第二段的第 18928 块。若页面为 512B 槽级别，目标页内字节为 2688。复核代号 12 和 owner 后解码分组。若相同顶点还拥有 Dense 类型，则通过 DenseRef 指向 DENSE 目录，目录中的 first_leaf=270000 对应 DENSE 的第三段第 7856 块。所有块号均相对各自的 Store，切换 Store 不再执行一次业务 ID 查找。

### 7.3 写入与分裂

插入先确定所属组，在已有空位页局部插入。有分裂需求时先构造新叶的左右范围，确保每个版本键恰好一次，继承原 next，连接新链，更新上界、根和首尾。根满时增加高度。不能只切换树根而保留旧 first 或前驱 next。

**首版结构修改采用可验证的保守策略。** 离线构建批量写连续叶。在线原型仅对固定范围、无需改变路由的单页变更使用原位更新。复杂分裂先在互斥写屏障下构建受影响组的新链与有序目录，在一处可原子发布的根描述符切换整组，再回收旧链。前驱不可原地先指向未发布的链。局部多页分裂需要后续验证有界 WAL 记录或可恢复的分裂状态机，未完成前不能将整组重建计为局部更新性能。大组重写会放大写入，须单独测量。

## 08　执行语义与查询优化

### 8.1 一条查询的实际路径

```cypher
MATCH (p:Person {id: $id})-[r:KNOWS]->(f:Person)
WHERE r.creationDate >= $from
RETURN f.id, f.name, r.creationDate
ORDER BY r.creationDate DESC, f.id ASC
LIMIT 20
```

1. 绑定 Person、KNOWS 和业务属性到列号或安全表达式。先按业务索引或属性扫描取得起点 VID。
2. 算术定位 Node 页，读取一个稳定槽副本。按 type_dir 只打开必要的 Inline、RXD 或 Dense 游标。
3. 获取边版本，尽可能融合可见性和时间戳读取。时间戳未覆盖时只访问一次对应可见 Heap 元组。
4. 定位目标顶点，检查必要的标签、顶点可见性与权限。排序依赖 `f.id`，必须在 Top-K 前得到。不得用 VID 代替业务 ID 破坏排序。
5. 保留确定顺序下的前 20 项，只为最终行取非排序字段 `f.name`。若可见性或过滤还未完成，禁止提前 LIMIT。

纯拓扑不必为每个中间点读取全部属性。只有在经验证的端点完整性、标签、权限和快照语义均允许时，才可省略目标点检查。已知 VID 只保证 O(1) 定位节点入口。目录、动态槽、可见性、扇出和实际 I/O 仍有成本。

### 8.2 内部接口草案

```c
GraphHandle *graph_open(GraphId id, Snapshot snapshot, AccessMode mode);
bool node_read(GraphHandle *g, uint64 vid, NodeCopy *out);
bool vertex_visible(GraphHandle *g, uint64 vid, Projection *cols, Slot *out);
Cursor *expand_open(GraphHandle *g, uint64 src, Selection sel);
int expand_next(Cursor *c, EdgeBatch *out, int capacity);
bool expand_seek(Cursor *c, uint64 neighbor);
void expand_close(Cursor *c);
void graph_close(GraphHandle *g);
```

类型为接口占位。`NodeCopy` 与 `EdgeBatch` 由调用者持有，不返回已解锁 Buffer 内的裸指针。Scan 生命周期绑定 ExecutorState、快照和 ResourceOwner。支持 rescan、LIMIT 提前退出、超时、取消、错误清理与多次打开。不可在持有内容锁时向上游返回一行并等待下一次调用。

### 8.3 CustomPath 成本竞争

| 候选 | 适用条件 | 主要估算项 |
|---|---|---|
| Direct Expand / Into | 小起点集合、已知邻居 | Node 页数、类型命中率、局部树高度 |
| Batch Expand | 多起点、较多共页 VID | 去重后页数、批大小、顺序恢复成本、内存 |
| 属性优先 | 高选择性时间、标签或业务谓词 | 候选数、反向遍历、候选交集 |
| 拓扑优先 | 较小前沿、标签和类型选择性强 | 每跳扇出、重复率、Heap 回表 |
| 双向 BFS | 两端已知且无权最短路径语义成立 | 两侧前沿代价、已访问集合、终止条件 |
| 关系回退 | 不支持的语义、图不可用、关系计划更便宜 | 原生 PostgreSQL 路径成本及重检 |

按 label、type、dir 和度数区间收集顶点数、零度比例、度数分位数、热点 VID、邻接编码字节、Dense 比例、叶利用率、Heap all-visible 比例与谓词选择率。统计带 generation 与采样时间，失效时回到保守估算。首跳基数可近似为各起点条件度数之和。后续按类型转移和邻居分布估计，不能把全图平均度简单连乘。Distinct 需估重叠率并设可达域上界。

```text
cost = startup + estimated_node_pages * node_page_cost
     + xd_pages * xd_page_cost + dense_pages * dense_page_cost
     + candidates * visibility_cpu + heap_probes * heap_cost
     + materialize + dedup + sort + spill
```

在 CustomPath 与普通关系路径间用统一 PostgreSQL 成本单位竞争，记录估计/实际行数、所选路径、强制候选耗时与选路损失。未见过的参数独立验证。只在等价语义下重排，禁止识别 IC 编号硬编码 SQL。`EXPLAIN (ANALYZE, BUFFERS, WAL)` 增补 node_pages、xd_pages、dense_dir/internal/leaf、candidate_edges、vm_skips、heap_fetches、spill_bytes、estimated_rows、actual_rows、route 和 fallback_reason。

### 8.4 多跳与语言边界

Batch 输入保留起点编号和必要重复行。终点 DISTINCT 可以按查询语义去重，计数路径、带边投影、最短路径枚举不得套用全局顶点去重。变长路径遵守所选 Cypher 方言的关系复用规则，按路径保留所需状态。双向 BFS 按前沿工作量选边，保存深度下界，在证明不存在更短解后结束。G4 和 G5 分别覆盖 5 跳、8 跳，另加环、自环、平行边、断开图及无路径测试。

按 `work_mem` 控制批次和哈希集合。超过预算使用可验证的分批、落盘或回退，不截断结果。图优化器、完整 Cypher、因子化处理中间结果和标准 SNB 读写工作负载分开验收。首版不引入矩阵预构建、额外异步 I/O 或预取项目。

## 09　MVCC、属性覆盖与权限

### 9.1 先分清三类成本

| 路径 | 跳过了什么 | 仍需做什么 |
|---|---|---|
| VID → Vertex X1 → 根 TID | VID B-tree 等值查找 | 查 Heap 及 HOT 链，按快照取版本 |
| 邻接项 → 边 TID 融合读取 | SQL 再次按 CTID 查边 | 一次可见性判断与必要属性读取 |
| Graph Index Only Scan | 满足条件时省去相应 Heap 页访问 | 正确版本副本、VM 检查、权限、并发与谓词重检 |

点和边分别判断。边页 all-visible 不能证明目标顶点页可见。使用根 TID 所属 Heap 的 Visibility Map，VM 未置位只表示需要检查。热缓存命中不等同于零次回表。

### 9.2 版本处理

| Heap 操作 | 索引对应操作 |
|---|---|
| 插入点或边 | 在 AM 入口记录 PG 提供的根 TID，边写双向入口，版本可见性由 Heap 决定 |
| HOT 更新未索引字段 | 根入口不改变，使用 Heap AM 的索引取行接口沿 HOT 链查找 |
| 非 HOT 更新 | 添加新根 TID，保留旧入口覆盖旧快照。更新端点时旧端与新端均可存在不可见项 |
| 更改标签、类型或 INCLUDE 属性 | 必须登记为真正的索引依赖，阻止错误的 HOT 跳过。创建新版本，旧值不能原位替换 |
| DELETE 或事务回滚 | 依赖 MVCC 隐藏不可见版本，等待 PG 确认可清理 |
| VACUUM | 使用对应 Heap 的 bulk-delete 回调去除死亡根的所有入口，之后才允许 Heap 复用 TID |

原则上使用 `table_index_fetch_tuple` 及相应的 begin/reset/end，传递同一 MVCC Snapshot，处理 call_again 和 all_dead。直接调用更低层的 Heap 函数须证明锁、HOT、谓词锁和快照语义等价。需要精确当前 CTID 或行锁的访问不能直接返回根 TID。

### 9.3 覆盖布局

基础格式不含 INCLUDE。后续为每一代登记覆盖列、类型、固定编码宽度、NULL 位图和布局摘要，改变配置需要重建。顶点覆盖区在基础记录尾部定长追加，槽宽按 8B 对齐，重新计算每页槽数。边按关系类型声明 stride，候选为 KNOWS.creationDate、HAS_MEMBER.joinDate、LIKES.creationDate。未覆盖的类型保持基础编码。Nullable 字段显式区分 NULL 和零。只有约束已证明 NOT NULL 时才可省略 NULL 位。

例如，C32 加一个 NOT NULL 的 8B 点属性，每槽 88B，每页 91 槽。可空时若用 1B 标志加 8B 数据再补齐，槽宽 96B，每页 84 槽。C32 一条边加定长非空 8B 后为 24B，48B 载荷仅可内联两条。混合宽度在独立的有效项计数与逐项长度前缀支持下解析。未实现该编码前，混合组全部放入带 stride 的 RXD。不得在 AM 回调中偷偷读取未登记为索引依赖的列。

### 9.4 跳过 Heap 的必要条件

```text
eligible = supported_mvcc_snapshot && graph_generation_valid
        && all_required_columns_covered && exact_version_encoding
        && no_row_lock_or_exact_ctid && security_checks_satisfied
if eligible && VM_ALL_VISIBLE(correct_heap, root_tid.block):
    perform_required_predicate_locking()
    use_index_values()
else:
    fetch_and_recheck_visible_heap_version()
```

PG 标准 Index Only Scan 利用 VM 清位、插入索引和页锁的顺序。自定义游标要证明跨 Store 读写具有同等同步，不能只复制条件表达式。在验证通过前关闭快路径。Serializable 初期回退核心关系访问，后续再验证 SSI、空范围、VM 命中和冲突检测。CustomScan 的“图覆盖”不能自动宣称为 PostgreSQL 标准 Index Only Scan，后者还需 AM 返回值接口和规划器支持。

### 9.5 访问控制

使用调用者权限执行，对两张表及实际访问列检查权限。RLS、安全屏障、不可下推谓词、行锁或隔离级别超出能力时，交由 PostgreSQL 原生语义路径处理。无等价路径时明确拒绝。不得为绕过检查以管理员身份执行图查询。辅助函数固定 search_path、按 OID 开对象，元数据仅由受控角色更改。验收必须覆盖隐藏边、隐藏端点与聚合计数泄露。

## 10　构建、并发、WAL 与回收

### 10.1 离线构建

1. 按 Heap OID 升序获取兼容的 DDL 与写入屏障，等待在途事务完成。打开受信任目录并核对列、类型、约束、可见性条件和空间预算。先估包含旧代、新代、排序临时文件与 WAL 的峰值。
2. 新建 BUILDING 代，初始化各自的块 0。按 VID 顺序批量初始化 Node 页，保留空槽。通过两个真实 PG 索引的构建语义收集根 TID，不用 `SELECT ctid` 快照代替完整的活版本索引构建。
3. 为每个边根生成 OUT 和 IN，按 `(owner_vid,type_dir,neighbor_vid,eid,root_tid)` 进行有界内存排序。超预算使用 PostgreSQL tuplesort/临时文件。超大顶点按类型统计，允许两遍读有序流，不在进程内物化全图。
4. 预估有效字节并决策迁移，先写子页、后写入口。填充整代元数据，验证无越界、双向一致、TID/owner 一致、目录与叶链一致。记录构建耗时、峰值、WAL 和每个 Store 空间。
5. 通过验证并完成旧快照处理后发布。静态阶段只允许受保护的冻结副本，业务写入不能在没有动态维护的情况下被默许。失败回滚并清理辅助对象。

### 10.2 并发基线

首版可写原型先用保守的图级读写屏障证明正确性。建议使用事务或资源所有者管理的 PostgreSQL 重量级锁，原型可在稳定的 NODE 元页上使用约定的页对象锁。扫描持共享锁直到关闭，维护操作在进入图修改前持互斥锁，更新所有相关入口后释放。图对象 DDL 另持关系级屏障，避免在两个物理代上取得互不冲突的页锁。对于读写同一图的复杂语句、重入、事务内游标和锁升级，初期拒绝不安全组合，验收后开放。

锁顺序为关系/图代、图级屏障、按 VID 排序的端点、按 Store 与块号排序的缓冲区。进入 AM 回调前已经持有的 Heap 锁需单独列入死锁分析。禁止在内容锁中等待外部事务、执行 SQL、分配可能阻塞的资源或做用户表达式求值。需要多页时先准备资源，取得锁后复核版本，遇条件变化释放重试。读者在锁内复制必要数据或在受保护的游标期间保留有效引用。错误清理必须覆盖 Buffer Pin、VM Buffer、快照、扫描描述符及临时文件。

后续才尝试分区 VID 锁、写者序列号与读者重试。必须证明访问多个批次时没有漏项、重复或已释放 TID 引用。图级串行写吞吐只作正确性基线，不能代表最终并发能力。

### 10.3 插入、迁移和恢复协议

以新增 `(u,v,eid,type)` 为例，Heap 已生成边版本。AM 在互斥屏障内按固定顺序处理 u 与 v。自环只锁一个顶点。结构选择可以不同。两个端点都写完前不能从 AM 成功返回。事务提交后其他快照才看到该边。写完 OUT 后抛错，已写的不可见入口交给 VACUUM，恢复检查必须允许这些残留。不能把写入索引页等同于用户事务提交。

| 阶段 | 物理动作 | 中断后的要求 |
|---|---|---|
| 准备 | 新块初始化，登记保守分配状态，不覆盖可达旧数据 | 旧入口完整。未完成的新页可识别为候选孤页。 |
| 写子树 | 记录新槽、叶、内部页与目录，先子后父，重建时包含仍可能被旧快照读取的根 | 旧入口仍可读，不允许从旧链先跳到新链。 |
| 发布 | 由一个受锁保护的根描述符切换可达结构。一次 WAL 记录覆盖所有需要同时切换的字段 | 恢复后每个入口只允许完整旧版或完整新版。 |
| 双端完成 | 对另一端执行相同协议，返回到 PostgreSQL 提交/回滚流程 | 无已提交单向边，未提交新版本不可见。 |
| 回收 | 排除所有持旧引用的读者，校验无引用后写 free 元数据 | 允许暂时浪费空间，禁止提前复用。 |

**发布的对象是索引结构，事务可见性仍由 Heap 决定。** 结构切换即使在事务失败后保留，也必须包含所有仍需要的旧根。不能依靠 PostgreSQL 回滚来撤销任意字节覆盖。大组迁移的临时空间不足时，在发布前失败并保留原结构。

### 10.4 WAL 约束

- 普通持久化对象优先使用 Generic WAL。用注册缓冲区返回的页副本修改数据，初始化页明确记录镜像。完成 WAL 记录后再解锁。按 PostgreSQL 18 目标头文件，`MAX_GENERIC_XLOG_PAGES = XLR_NORMAL_MAX_BLOCK_ID = 4`。基线采用单 Relation、小记录的发布协议，不依赖无限数量缓冲区或跨 Relation 一次记录。
- 各 Store 必须遵守相同持久化策略。确保每个引用所需的新块、页初始化和有效载荷 WAL 先于根发布。不能假设跨多个 Generic WAL 记录天然原子。页 LSN、校验和与刷盘顺序交给核心机制。
- 每个结构变更要标出发布点，并定义失败回收路径。首版在独占维护窗口用完整可达性扫描找孤页。不得将缺少分配提示的页直接当作 FREE。日志容量不足时先拆成可重放状态，而后再评估专用资源管理器。
- 在独立临时集群执行故障注入，覆盖建页后、子树后、根切换前后、OUT 与 IN 之间、提交前后和回收中断。分别核对已提交结果、无效版本、页校验、未发布孤页、二次重启和备库重放。禁止在基准数据主副本上做破坏性故障测试。

### 10.5 VACUUM 与版本回收

1. Vertex AM 只使用 vertex 回调判断点根是否可删。Edge AM 只使用 edge 回调判断边根。两边的 TID 值可能碰巧相同，必须携带 Heap 身份。
2. `ambulkdelete` 可能分批多次调用。一次扫描覆盖 Inline、XD、Dense 中所有相关根。删除必须对重复调用幂等。边的两个方向均删除后才能结束该批。首版允许完整扫描，记录写放大与时长，后续再考虑按 Heap 块范围优化。
3. 从已发布结构移除以前，必须与可能持有旧 TID 的扫描者同步。尤其要证明跨批次游标、旧快照与 Heap 行指针复用安全。释放槽位与 Heap 死根回收是两个层次。
4. `amvacuumcleanup` 汇总实际物理页、版本、死项和空闲量。辅助 Store 有自己的空间统计与清理协议。碎片可先复用，尾部截断需独占、安全检查与可恢复协议。普通 VACUUM 不承诺缩小文件。
5. `check_graph(full)` 对固定槽、版本链、槽代、目录、叶链、兄弟顺序、双向可见边、可达与空闲集合分别核验。发现结构损坏时停止使用该代，保留证据并执行整图重建。

## 11　设计依据与需要验证的假设

### 11.1 已核对的历史基线

0.7.9-E10 已经把 VID 到 Heap 根 TID 的定位做成独立实验性索引。其 SF1 模型有 8 张点表和 1 张边表，8 个新增定位索引共 24.40 MiB。边结构为 16B，邻接 Anchor 为 64B，已有 Inline、池和 Dense 机制，点与邻接入口分开。现有 AM 预留固定槽空间，超限会报错。0.8 的单点表、独立动态 Store 和统一 X1 均属于新方案。

E10 对 E9 的两组交错静态 33 项热测分别下降 8.52%、8.15%，独立整批平均慢 0.33%。这说明独立批次波动不可忽略。先前 SF1 边访问专项中，5 组每组 512 个起点的各组中位数相加，纯拓扑 45.79ms、一次可见性与取属性 97.36ms、然后按 CTID 再取的双访问方案 210.36ms。前两者投影不同，不能以差值预报 INCLUDE 性能。历史结果不作为 0.8 验收成绩。

### 11.2 SF1 离线容量模型

输入为现存 SF1 静态文件，3,181,724 个顶点、17,256,038 条边、16 类关系。重复扫描得到相同计数，附带的聚合文件可用于独立复算。双向展开共 34,512,076 个邻接项。度数以 OUT + IN 计，自环占两个物理项。下表描述初始数据，不含 MVCC 残留版本。

| 度数 | 本档顶点 | 累计占比 |
|---|---:|---:|
| 0 | 0 | 0.00% |
| 1 | 8,188 | 0.26% |
| 2 | 1,359 | 0.30% |
| 3 | 2,113,590 | 66.73% |
| 4 | 67,595 | 68.85% |
| 5 | 87,072 | 71.59% |
| 6 | 98,955 | 74.70% |
| 7 | 103,465 | 77.95% |
| 8 | 102,828 | 81.18% |
| 9 | 97,721 | 84.26% |
| ≥10 | 500,951 | 100.00% |

三条基础边可内联时覆盖 2,123,137 个顶点。两条仅覆盖 9,547 个。覆盖属性使一部分三条边退到 XD 的可能性必须单独测量。不能把顶点比例解释为查询命中率，真实访问受热点分布影响。

**模型**　16B 槽头，每个非空方向 8B 目录项，每条边 16B 或 24B。超过预算时按类型总字节数从大到小迁出。下表“组”按顶点和类型计，合并 IN/OUT，与实际方向目录项数不同。该模型只统计初始路由，未模拟槽位取整、页填充、索引版本、WAL 或访问延迟。

| 项宽 | 预算 | Dense 顶点 | 整点迁移组 | 按类型迁移组 | 整点迁移项 | 按类型迁移项 |
|---|---:|---:|---:|---:|---:|---:|
| 16B | 1024 | 39,051 | 201,290 | 61,546 | 17,186,076 | 16,489,835 |
| 16B | 2048 | 19,457 | 117,117 | 33,382 | 15,521,074 | 14,637,688 |
| 16B | 4096 | 11,316 | 76,761 | 18,951 | 14,131,543 | 12,850,083 |
| 24B | 1024 | 56,764 | 275,898 | 84,677 | 18,069,899 | 17,351,716 |
| 24B | 2048 | 28,660 | 157,389 | 47,206 | 16,444,293 | 15,694,683 |
| 24B | 4096 | 14,976 | 95,877 | 25,864 | 14,873,363 | 13,832,315 |

W64、2048B 下，按类型迁移少约 70.01% 的组，Dense 邻接项仅少约 4.56%。因此第一项假设是小目录与小组空间浪费会减少。需要通过实际分组访问次数、总索引体积和端到端延迟检验。4096B 在此仅作分界敏感性模拟。

### 11.3 空间核算

```text
node_blocks = 1 + ceil((max_vid + 1) / nodes_per_page)
node_bytes  = node_blocks * BLCKSZ
xd_blocks   = 1 + sum(ceil(slots_in_class / slots_per_page))
leaf_min    = sum_over_dense_direction_groups(ceil(n / leaf_capacity))
```

假设 VID 连续为 1 至 3,181,724，原始 C32 节点页约 248.59 MiB，W64 约 322.84 MiB，均含一页元页。实际总量还包括 XD、目录、内部页、叶页、版本、空闲、管理索引及普通约束索引。边上每端额外 8B，若对所有边双向复制，净载荷约 263.31 MiB。仅 KNOWS、HAS_MEMBER、LIKES 共 3,982,587 条边约 60.77 MiB，均未计 NULL、对齐和迁移。重建峰值还需为旧代、新代、排序与 WAL 留出空间。

## 12　开发顺序与逐阶段验收

### 12.1 建议模块

| 模块 | 责任 | 主要不变量 |
|---|---|---|
| `catalog/graph.c`、`ddl.c` | 注册、锁、对象依赖、重建、失效 | 两 Heap 一代发布 |
| `am/vertex.c`、`am/edge.c` | 各自的 build/insert/bulkdelete/vacuumcleanup 和列依赖 | 一个回调只解释所属 Heap 的 TID |
| `store/format.h`、`page.c` | 布局编码、边界检查与页初始化 | 所有页先验版本与容量 |
| `store/node.c`、`versions.c` | 定位、主槽、版本引用 | 不覆盖旧快照 |
| `store/rxd.c`、`dense.c`、`allocator.c` | 槽池、目录、树、可达性与回收 | 同一类型的所有版本只在一处 |
| `store/wal.c`、`verify.c` | 记录发布、故障注入与全量核对 | 恢复后无悬空和错误复用 |
| `exec/expand.c`、`visible.c`、`path.c` | 游标、可见性、覆盖与路径语义 | 结果与等价 Heap 查询一致 |
| `planner/stats.c`、`cost.c`、`cypher/bind.c` | 逻辑绑定、统计、候选与代价 | 不依赖查询编号 |

目录为建议分工，开发时先拆分可复用的 E10 代码与专用基准适配。保留 E10 独立基线和旧格式判别，禁止以相同格式号解释新页面。

### 12.2 验收矩阵

下列用例均为**待执行**。每一阶段保留先前用例并增加本阶段用例。A–H 是 0.8 的开发阶段，按 A 文件与目录、B 固定槽、C 稀疏槽、D 稠密组、E 版本与覆盖、F 写入与恢复、G 执行优化、H 端到端执行。每个用例记录输入、期望、实测、构建标识、日志、执行计划及故障点。没有执行、环境受限和失败必须分列。A 至 D 使用隔离实例和测试夹具，E 起增加多会话版本与覆盖测试。

| ID | 阶段 | 操作 | 通过条件 |
|---|---|---|---|
| A01 | 文件与目录 | 两点一边建图，查询系统目录和 pg_relation_filepath | 两个维护索引绑定正确的 Heap，三个 Store 物理标识不同，块 0 代号一致 |
| A02 | 文件与目录 | 独立扩展三个 Store，测试 131071、131072、131073 块 | 首段与后续段读回相符，其他 Store 的逻辑长度和已存内容不变 |
| A03 | 文件与目录 | 在创建中、代际切换前、删除中回滚与独立临时库崩溃重启 | 无半发布图，业务行保持，未完成对象能回收 |
| A04 | 文件与目录 | 分别触发 REINDEX、TRUNCATE、CLUSTER、VACUUM FULL、DROP CASCADE 与旧计划重用 | 拒绝、失效或整图重建路径可观察，旧 TID 永不误读 |
| A05 | 文件与目录 | 任一 Heap 在静态期尝试写入，模拟错误物理代和缺失对象 | 冻结屏障生效，旧计划不能越过目录核验 |
| A06 | 文件与目录 | 身份受限用户访问附属 Relation、触发 autovacuum 与 ANALYZE | 不泄露图数据，不以 Heap 语义误读自定义页，维护动作可追踪 |
| B01 | 固定槽 | 逐个运行第 4 节所有跨页和分段向量 | 页号、槽号、偏移与读回 VID 一致 |
| B02 | 固定槽 | 空槽、跳号、最大 ID、越界输入、C32 升 W64 | 越界被拒绝，切换格式通过显式重建完成 |
| B03 | 固定槽 | 插入 0–3 条无覆盖邻接和有入边无出边的点 | Inline 精确还原，满足条件时只需一张节点数据页 |
| B04 | 固定槽 | 两端更新同页不同槽及同槽两个区域，注入旧格式页 | 不丢失另一端字段，格式不兼容被识别 |
| B05 | 固定槽 | 构造旧代、截断页、错 Store、错误 owner 与超大偏移 | 查找安全失败并区分损坏与空槽，不能越界访问 |
| C01 | 稀疏槽 | 第 4 条边触发外置，各容量边界下、等于、上各测一次 | 使用最小合法尺寸级，剩余边不重不漏 |
| C02 | 稀疏槽 | 生成分组、反向、乱序、平行边和自环，逐组扫描 | 每种方向结果与 Heap 多重集相同，自环 BOTH 只出一次 |
| C03 | 稀疏槽 | 复现 W64 的 3184B → 776B 算例，注入非法长度及过期槽号 | 只迁移 LIKES，余组使用 1024B。损坏报错 |
| C04 | 稀疏槽 | 并行分配、用尽一个尺寸级、旧读者占用及槽代回绕 | 不重复分配，不提前复用，发生回绕先隔离 |
| C05 | 稀疏槽 | 双向同类型一端迁移，另一端仍是 Inline，同时保留不同类型 | 当前 VID 的 IN 和 OUT 同时迁移，对端及其余类型不误迁，结果完整 |
| D01 | 稠密组 | 构建一组大 LIKES 与小 WORK_AT、KNOWS | 指定小类型无关 Dense 叶访问为零，无类型查询不重不漏 |
| D02 | 稠密组 | 单叶、首分裂、多层、相同邻居横跨多页 | first 扫描和 root seek 与排序参考相同，首尾、上界、链无错 |
| D03 | 稠密组 | 目录共享、扩展根、不同方向和超大 VID 热点 | owner 隔离，所有存在与不存在类型查找正确 |
| D04 | 稠密组 | 10 万与 100 万边，比较 Expand All、Into 和双游标 | 完整扫描不下探内部树，定点查询不全扫。内存上限与落盘可核验 |
| E01 | 版本与覆盖 | 两会话长快照，加 HOT 与非 HOT 更新、回滚 | 两代根与覆盖值分别匹配旧、新快照 |
| E02 | 版本与覆盖 | VM 全可见、更新清位、普通 VACUUM 后复测 | 只在符合条件时跳 Heap，精确 CTID 请求走 Heap |
| E03 | 版本与覆盖 | 仅点、仅边、两者覆盖及 NULL、未覆盖列 | 结果、排序、NULL 和过滤语义一致，统计分开显示 |
| E04 | 版本与覆盖 | RLS、列权限、隐藏端点、Serializable、FOR UPDATE | 安全回退或拒绝，无多余结果与计数泄露 |
| E05 | 版本与覆盖 | 删除并 VACUUM 后重用同一 TID，点表与边表构造同号 TID | 旧引用不可命中新行，另一张表记录不受影响 |
| E06 | 版本与覆盖 | 同一 VID 多次非 HOT 更新后清理主槽、提升额外版本 | 标签与覆盖值跟随可见根，原有关系入口与双向计数不变 |
| F01 | 写入与恢复 | INSERT、COPY、UPDATE 端点/类型、DELETE、子事务回滚 | 每次提交用两侧全量参考核对，回滚不可见 |
| F02 | 写入与恢复 | XD 扩容、Sparse 升 Dense、叶分裂每个发布点注入故障 | 临时库恢复两次，一致可达，无提前重用，孤页可回收 |
| F03 | 写入与恢复 | OUT 完成后中断。提交成功后立即中断 | 已提交双向可见，未提交两端均不可见 |
| F04 | 写入与恢复 | 多会话反向写、长读、VACUUM、取消和锁超时 | 无错误行、永久阻塞或 Buffer 泄漏，记录等待及重试 |
| F05 | 写入与恢复 | 空间耗尽、校验错误、基础备份、备库回放与逻辑恢复 | 错误不发布半成品。重建后和重放后全量对账通过 |
| G01 | 执行优化 | 同一计划强制图优先、属性优先、批量、回退 | 结果一致，规划和执行统计与真实路径对应 |
| G02 | 执行优化 | 两跳基数及 IC5 选路，使用独立留出参数 | 报告估计误差、选路后悔值及最差参数，不以训练集代替 |
| G03 | 执行优化 | 5、8 跳及环路、平行边、最短路径、Top-K 并列值 | 按各查询的集合、多重集和路径约束逐行核对 |
| G04 | 执行优化 | 小 work_mem、LIMIT、取消及预编译计划重用 | 退化路径完整，内存、落盘和清理可观测 |
| G05 | 执行优化 | 以不同起点顺序、重复种子和多条同终点路径调用 Batch Expand | 保留来源与查询指定重数，只有显式 DISTINCT 才合并对应投影 |
| H01 | 端到端 | 静态 SF1 33 项，每项 5 组输入 | 每轮 165 个结果与参考一致，不能只比行数 |
| H02 | 端到端 | C32/W64、整点/按类型、基础/覆盖逐项对照 | 每轮只改已声明变量，区分布局与 SQL 收益 |
| H03 | 端到端 | 对比 E10、PG B-tree、Neo4j Block 并复查独立整批 | 报告所有查询及波动，复用基线附等价性证明 |
| H04 | 端到端 | 写入混合负载与重建压力独立记录 | 吞吐、尾延迟、WAL、峰值空间、恢复和读一致性都有证据 |

### 12.3 最小语义夹具

点集合 `{1,2,3,4,5}`，第 5 点孤立。边按 `(eid,src,dst,type)` 为 `(11,1,2,1) (12,1,2,1) (13,2,1,1) (14,1,1,1) (15,1,3,2) (16,3,4,2)`。

| 查询 | 期望结果 |
|---|---|
| 1 号点，类型 1，OUT | EID 11、12、14 |
| 1 号点，类型 1，IN | EID 13、14 |
| 1 号点，类型 1，BOTH | EID 11、12、13、14，共 4 条 |
| 1 到 2，类型 1，OUT | EXISTS 为真，匹配边数 2 |
| 1 号点，类型 1，BOTH，终点去重且允许起点 | VID 1、2 |
| 1 到 4，仅类型 2 的 OUT 最短路径 | 长度 2，经 3 |
| 5 号点任意扩展 | 空集合 |

双向自环的物理入口数为 2，语义结果为 1。可以用独立 SQL 对照，同一个 WHERE 中使用 OR 防止自环重复，多条平行边保留 EID。

```sql
SELECT eid, CASE WHEN src = $1 THEN dst ELSE src END AS other
FROM edge
WHERE type_id = $2 AND (src = $1 OR dst = $1)
ORDER BY eid;
```

## 13　SF1 端到端验收方案

### 13.1 比较口径

沿用磁盘驻留、静态、只读、热缓存。对所有引擎单独运行，限制同机 CPU、内存和并行度。PG Heap 与图索引和 Neo4j 数据目录使用磁盘，允许引擎缓存和 OS 页缓存。记录磁盘、内核、CPU 限额、内存上限、shared_buffers、work_mem、JIT、Neo4j heap/page cache、数据库版本、驱动、格式和查询文本哈希。常规回归不清缓存，不增加冷读或异步 I/O 项目。

**指标边界**　IC1–IC14、IS1–IS7 加 G1–G12 为 21 个 SNB 读取场景与 12 个项目专项，总计 33 项。该静态套件不代表官方完整 LDBC SNB 审计成绩，不包含标准更新流、调度和吞吐认证。完整 Cypher 与标准读写基准继续作为独立里程碑。

### 13.2 查询矩阵

| 编号 | 内容 | 重点核验 |
|---|---|---|
| IS1–IS3 | 个人资料、最近消息、好友列表 | 点定位、边时间戳、延迟投影 |
| IS4–IS7 | 消息内容、作者、论坛、直接回复 | 单条查找、规划开销、短路径回退 |
| IC1–IC4 | 人员检索、最近消息、两国发帖、新标签 | 多跳去重、时间与属性顺序、排序 |
| IC5–IC9 | 论坛、标签、点赞、回复、好友网络最近消息 | 成员日期、Top-K、重复路径和波动 |
| IC10–IC12 | 推荐、工作、标签类别 | 两跳排除、覆盖列和多类型 |
| IC13–IC14 | 最短距离、加权路径结果 | 双向搜索、全部规定路径及权重 |
| G1–G5 | 双向 1、1–2、1–3、1–5 跳，出向 1–8 跳去重计数 | 逐跳前沿、已访问状态、纯拓扑成本 |
| G6–G8 | 入向好友、双向好友、评论作者 | 短扫描、方向与目标定位 |
| G9–G12 | 边存在、共同好友、最短距离、好友关系时间过滤 | 定点 seek、双游标、BFS、边覆盖 |

### 13.3 避免把数据模型变化算成索引收益

1. **主对照**　把旧模型各标签导入同一 vertex 表，保留全局 VID 与 `(label_id,business_id)` 一一映射。Post 与 Comment 的 Message 语义、属性类型、时区、NULL、排序规则和并列次序逐项核对。PG B-tree 与 pgadj 在同一份两表数据和相同约束上对比，记录各自额外索引。比较前核对 8 类点、16 类边计数及全量端点。
2. **归因对照**　同一编译器和逻辑查询，逐项比较统一入口、稀疏分级、按类型 Dense、点覆盖、边覆盖和两者同时覆盖。独立报告属性改写、Top-K 下推、成本策略收益。E10 若仍用八点表，只作历史系统参照。
3. **跨引擎**　Neo4j Block 使用同一逻辑图、参数和结果语义，记录实际执行的 Cypher、索引与配置。若数据、语句、参数、资源、版本或协议变化，受影响基线重测。老八点表 B-tree 不能直接替代两表主对照。测试可比性与结果参考可复用性分别判断。

### 13.4 测量与交付规则

- 建议初始协议为 3 轮起预热，最近 3 整轮总时长极差除以中位数不超过 5% 时开始正式测量，最多 10 轮。未稳定标注并查明原因，保留所有样本。阈值是实验建议，变更需随报告说明。
- 正式测量建议至少 8 轮。每轮固定 165 个参数实例，以相同公布随机种子打乱。可共存的同库方案采用交错并交换先后次序。无法共存的进程和跨库方案分开运行，安排反序独立批次。保留预热标签。
- 客户端计时包含查询参数、Cypher 入口、执行、取完结果、解码及提交。精确验证有序结果、重数、NULL、路径与必要的浮点容差。EXPLAIN、结果验算及故障注入独立采样，不混入计时。
- 逐查询列出每组参数的中位数、样本量、P50/P95、按轮总时长、胜轮、相对变化和异常。`降幅 = (基线时间 − 候选时间) / 基线时间`。用相同配对轮次计算区间，额外列出整套和 IC/IS/G 分组，禁止只汇总获胜查询。
- 建议把重复出现的单项 P50 或 P95 恶化超过 10% 作为复查信号，连同绝对毫秒、波动和样本量报告。若独立批次与交错结果方向相反，结论写“尚未稳定复现”。不设未经实测的领先倍数。
- 每轮归档 build、配置、查询与参数哈希、结果摘要、原始 CSV、单独的计划样本、空间、WAL、错误日志和未执行清单。正确性、恢复与安全是硬门槛。性能结论必须由可比对照给出，不能用模拟直接推定。

## 14　风险清单与参考资料

### 14.1 继续开发前的检查点

| 风险 | 先行验证 | 未通过时 |
|---|---|---|
| 两个 AM 维护一个 Node，DDL 可绕过 | A01–A05、B04 | 保持受控只读或双索引对照，记录需要的 PostgreSQL 变更 |
| VID 空洞导致扩容失控 | B02，使用真实 max_vid 估算 | 切换紧凑分配或明确拒绝导入 |
| 增加 INCLUDE 破坏三条边内联 | E03、H02，对比 XD 读次数 | 维持基础格式或只给部分类型覆盖 |
| 目录碎片、DENSE 大组重写 | D03、D04、F02、H04 | 调整尺寸级、局部分裂协议和写入优先级 |
| 旧 TID、旧快照、回放和安全 | E01–E05、F01–F05 | 禁用有风险快路径，禁止开放对应生产能力 |
| 两表迁移改变基线 | H01–H03 | 用同模型重测，历史数据另列 |

### 14.2 代码阅读索引

Neo4j 对照版本为本地检出的 `2026.11.0`，提交 `60ecacb5367523cd13217e86342047e25c557632`。借鉴物理组织与访问策略，自行实现 PostgreSQL 页格式。下列链接指向源码，各版本行号可能变化。

- [Neo4j SharedStore](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/SharedStore.java#L59-L76) 与 [BareBoneSingleFileStore](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/BareBoneSingleFileStore.java#L241-L254)　同槽记录与 ID 计算。
- [NodeFormat](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/NodeFormat.java)、[DynamicStore](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/DynamicStore.java) 与 [NodeRelsFormat](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/NodeRelsFormat.java)　节点、关系扩展与动态分配。
- [MutableRelationships.moveToDense](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/MutableRelationships.java#L623-L645)、[DenseLayout.compare](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/DenseLayout.java#L110-L124) 与 [MultiRootDenseRelationshipStore](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/MultiRootDenseRelationshipStore.java)　按类型迁移与局部有序访问。本文 2048B 预算和槽宽是 pgadj 候选值。
- [PostgreSQL 18 文件布局](https://www.postgresql.org/docs/18/storage-file-layout.html)、[页面布局](https://www.postgresql.org/docs/18/storage-page-layout.html)、[md.c](https://github.com/postgres/postgres/blob/REL_18_STABLE/src/backend/storage/smgr/md.c) 与 [relpath.h](https://github.com/postgres/postgres/blob/REL_18_STABLE/src/include/common/relpath.h)　分段、fork、页面与物理文件管理。
- [Index AM](https://www.postgresql.org/docs/18/indexam.html)、[Table AM](https://www.postgresql.org/docs/18/tableam.html)、[pg_index](https://www.postgresql.org/docs/18/catalog-pg-index.html)、[Custom Scan](https://www.postgresql.org/docs/18/custom-scan.html)　维护入口、持有对象与计划接口。
- [HOT](https://www.postgresql.org/docs/18/storage-hot.html)、[Index Only Scan](https://www.postgresql.org/docs/18/indexes-index-only-scans.html)、[nodeIndexonlyscan.c](https://github.com/postgres/postgres/blob/REL_18_STABLE/src/backend/executor/nodeIndexonlyscan.c)、[索引锁](https://www.postgresql.org/docs/18/index-locking.html)　版本可见性与并发。
- [Generic WAL](https://www.postgresql.org/docs/18/generic-wal.html)、[generic_xlog.h](https://github.com/postgres/postgres/blob/REL_18_STABLE/src/include/access/generic_xlog.h) 与 [xloginsert.h](https://github.com/postgres/postgres/blob/REL_18_STABLE/src/include/access/xloginsert.h)　页注册、有效字节与记录上限。

本项目可复核材料包括 `v79e10/storage.h、am.c、bulk73.inc、cursor.c、vertex.c`，历史报告 `pgadj079-E10.md`、`pgadj-heap-sf1.html` 与本次配套离线统计。文档配套包中的 CSV 为验收登记模板，离线脚本只核算模型和示例，不代替 PostgreSQL 扩展回归。

