# pgadj 0.8-L3 写入实现和复现

基线为 83e4ab9。点和边仍由 PostgreSQL 18 的两张 Heap 保存。NODE 固定，Relationship XD 和 Dense 保存邻接。拓扑路由版本由 slot_history 及其 VID Hash 索引管理。没有新增属性 Store。实验版本要求管理员通过 pgadj.mutate 和 pgadj.detach_delete 在 READ COMMITTED 下写入，同图写事务串行。此包的扩展安装号仍为 0.8.0。仅在隔离的新建实验库中运行。旧二进制无法解释新写入的分支顺序标记，不可降级后直接打开。

## 与 Neo4j 2026.11.0 的对应关系

对照社区源码提交 60ecacb5367523cd13217e86342047e25c557632。链接按源文件定位。

- [MutableRelationships](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/MutableRelationships.java#L271-L344) 在稀疏编码空间紧张时选择类型迁移，过滤器用于判断哪些类型可能已经进入 Dense。不同类型可共存于稀疏和 Dense 存储。
- [DenseKey](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/DenseKey.java#L34-L55) 给出了类型、方向位、邻居 ID、紧凑关系 ID 的比较顺序。自环同时设置两个方向位。
- [Stores](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/Stores.java#L652-L699) 有两条实现路径。[MultiRoot](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/MultiRootDenseRelationshipStore.java#L335-L388) 按节点管理树根，[SingleRoot](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/SingleRootDenseRelationshipStore.java#L360-L389) 将节点纳入键。报告只确认实测为 block-block-1.1，不从格式字符串推断具体树实现。
- [BlockTransactionApplier](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/BlockTransactionApplier.java#L641-L716) 对创建和更新执行写入，对删除执行移除。按类型和方向合并度数变化，三个操作的增量分别是 +1、0、−1。底层 [GBPTreeWriter](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/index/src/main/java/org/neo4j/index/internal/gbptree/GBPTreeWriter.java#L199) 和 [InternalTreeLogic](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/index/src/main/java/org/neo4j/index/internal/gbptree/InternalTreeLogic.java#L1092) 负责搜索、修改、分裂和再平衡。一次写操作并不保证只涉及一页。

## 实现阶段

### A　单条关系的局部维护

在 src/storage/dense_edit.inc 中先选中端点的类型和方向组，按邻居 VID 和 EID 的组合寻找叶页。TID 随非 HOT 更新变化，不参与旧条目的逻辑匹配。修改叶页，必要时将短键拓宽或平衡分裂，复制沿途祖先、替换包含式上界和组目录，保留其他子树。访问通过共享缓冲区和 Generic WAL。由可见的 slot_history 行决定读取哪个根。

复制出的根以 first=0 标记。迭代器使用有界分支栈按根的子节点顺序扫描，保留 last 校验，避免把旧叶的后继指针接入新版本。定位某个邻居时使用其第一个可能出现的分支，平行边可跨页。原有连续树仍走兄弟链。目录仍整体发布。单页增删或成对叶、缺失类型、需要降级、叶下溢、分支容纳不下新增分隔项、同一端点一次多条变更等情况继续走端点重排。新页在提交前已写 WAL，回滚和旧版本会留下物理页，需显式 compact 才能回收。

### A2　混合关系的边属性变更

第一轮 SF1 中真实 KNOWS 更新的扫描量没有下降。关系类型分散在不同层时，目标类型可能位于 Inline、Relationship XD 或独立的小叶。更新 TID 或覆盖属性不会改变拓扑权重。L3 最终版只重新编码对应的稀疏部分或独立叶，保留无关的 Dense 树根，避免按总度数重建。hub.py 验证同一 2 万边节点同时容纳 1、20 和 160 条另一类型的边，比较树根、可见 TID 和双向可达性。初版数据在 results/pre。

### B　级联删除和路由发布

保留原有受管删除路径。去重 EID，删除 Heap 边并同时维护两个端点，随后删除无边顶点。单个内联邻接删除可直接核对并移除目标项。修改至少 16 个端点时，在哈希表中每个 VID 只产生一个版本，每批至多 2,048 个槽，使用一个含 UPDATE 和 INSERT 的 SQL 语句发布。单条版本键仍为 generation 和 VID。锁定规则及 Heap 可见性沿用 L2。仍须查找相邻边及维护所有反向条目，复杂度随邻接数增长。

### C　批量更新属性

顶点非 HOT 更新按 VID 排序，每个 NODE 页统一提取旧 TID、保留字段和历史指针。按 TID 日志的页边界追加旧根，先写日志，再用一个 Generic WAL 记录发布该 NODE 页上本批次所有新根和字段保留位。不同槽独立计算失效掩码，大标量仍回表。可见性由 Heap 快照判定，回滚后只会保守降低覆盖命中率。该优化减少 WAL 记录和锁操作，Heap、普通索引、属性转换和提交仍有成本。

## 新增验收和复现

使用 PG18 的 8 KiB 页、Linux、Python 3、psycopg2、neo4j 驱动、zstd、编译工具和 pandoc。原始 SF1 数据和数据库二进制不随包分发。外部依赖、表结构和运行环境参见 ../k/README.md。以下命令在独立副本的 tests/l3 运行，预先配置环境变量。构建或运行前将原结果移出工作副本。

~~~bash
export LAB_ROOT=/path/to/lab
export PG18_PREFIX=$LAB_ROOT/pgcore/dist/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
export SF1_DIR=$LAB_ROOT/sf1ro/input
export NEO4J_HOME=$LAB_ROOT/neo
bash ../build.sh normal
for t in dense deep cascade batch hub durable; do bash small.sh "$t"; done
taskset -c 0,1 bash control/stage.sh dml
bash sf1.sh
bash build/cluster.sh stop
~~~

- dense 通过 Heap 的 EID、邻居、可见 TID 验证并行边和双向读取，验证旧快照、回滚、短键拓宽和 VACUUM。deep 用 18 万条边验证三层树、分支边界和定位。cascade 包含 30,002 条边、重复删除键、共享端点和自环。batch 跨 NODE 和历史页，检查 1,225 个 TID、旧快照和回滚。durable 在专属临时实例提交多层变更和更新 500 个顶点，验证立即停机恢复，再验证检查点之后未提交的变更被回滚。
- 对 L2 用单独的工作副本，将 L_EXTENSION_ROOT 和 K_RECHECK_LIB 指向 L2 源码根和对应共享库。保留两份结果目录。sf1.sh 根据 ../k 脚本创建本地符号链接，先导入 31 份数据，运行 24 项、混合、批量、重启后检查，再执行 insert.py 和 ldbc.py。两个版本各用全新目录。原始 pg24.json 沿用了公共脚本中固定的 engine 文本，版本由外层目录和构建决定。
- Neo4j 24 项和混合、批量复用 ../k/results。新增的单行插入和 LDBC 单独导入，先在 neo/input 链接 SF1_DIR。运行 bash neo/run.sh，再在独立终端运行 bash neo/run.sh start。用 (cd neo && taskset -c 0,1 python3 neo_check.py) 核对后，分别执行 taskset -c 0,1 python3 insert.py neo 和 taskset -c 0,1 python3 ldbc.py neo。结束后 bash neo/run.sh stop。仅使用隔离的无鉴权本地实验库。
- [Interactive v2 官方模板](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/tree/cf9eb70be5016f05da0d81944a1c8892c85ebfe5/cypher/queries) 保留在 queries 目录，附 Apache License 和 NOTICE。Neo4j 直接运行，pgadj 用等价的存储操作和图遍历执行。数据包含 SF1 已有 Person、城市、国家、公司、大学和标签，新增实体为确定性测试参数。U7r 代表回复评论。结果核对覆盖已创建的出边、端点、关系属性、级联数量与最终清理，仅证明这些参数下的行为。没有运行官方 driver、计分、更新流或隔离级别认证。
- 随包数据可在 tests/l3 直接运行 python3 report.py /tmp/l3-report 重算，无需数据库。写入表按正式轮中位数比较。摘要中的 HOT 和 owners 分别是每次操作的 HOT 行数和受影响端点数中位数。混合操作原始数据在各自的 mixed.json。LDBC 的原始纳秒记录只供排查，包含预编译状态、客户端往返等差异。

## 回归范围

PGXS 使用 PGADJ_CORE_ONLY=1。结果保存在 results/pgxs.log，包含 J10 和 J11 回归、原有 openCypher TCK 子集、K 和 L 的受管写入及新场景。新增的故障注入只对 small.sh 建立的私有、禁用 TCP 的临时实验库执行。日常实例不需要做任何停机操作。

测试数据的构建版本和源文件摘要在 results/versions.json。控制实验由 control/stage.py 复跑，L2 与 Neo4j 结果为同一套历史参数。完整归档含三次 SF1 运行的原始结果和既有 Neo4j 样本。外部依赖按各项目的发行许可取得。
