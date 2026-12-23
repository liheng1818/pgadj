# pgadj 0.8-C · Relationship XD Store

PostgreSQL 18 静态图索引实验。原生内核保持不变。vertex、edge 仍是普通持久化 Heap。两个 pgadj_bind 索引的构建回调取得点、边根 TID。NODE、RXD、DENSE 是三个独立的持久化 Relation。设计原稿位于 `docs/pgadj-0.8-design.md`，冻结哈希见 `docs/E10.lock`。当前实测见 `results/C/`，A、B 历史结果分别在 `results/`、`results/B/`。

**限隔离实验实例，使用全新数据库。** 需要管理员权限，注册数据库级 DDL 事件触发器。A、B、C 的扩展 SQL 均使用研发版本 0.8.0，未提供原地升级脚本或混用旧动态库的兼容性。旧库先用旧版解除图绑定，再在新实验库用业务表重建。禁止以旧版库文件直接替换新版。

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
```

- normal 不含故障注入符号，执行 A11、B11、C07。输出 `build/normal.json`。
- lab 在测试二进制中启用 A 阶段控制页布局，复测 A01–A10、A12。输出 `build/passed.json`。
- node 使用同一测试编译选项，执行 B01–B10。输出 `build/node.json`。仅在 B01 中打开限定向量的稀疏分段夹具。
- rxd 执行 C01–C06、C08–C11。输出 `build/rxd.json`。C04 使用独立测试池与四个真实连接。
- 脚本对新建实例执行立即停机、WAL 恢复和离线校验。以退出码为准，失败时看 `build/progress.json` 和 `build/last-server.log`。
- 已附 PGXS Makefile，验收采用 `tests/build.sh` 和私有 PostgreSQL 18.7 安装目录。测试不会写入系统 PostgreSQL 目录。
- 仅核对发布包中的记录与散列时，运行 `python3 tests/verify_c.py`。它不连接数据库，不重跑用例。`tests/verify.py` 和 `tests/verify_b.py` 仅检查历史记录。

## SQL 示例

适用于已经安装当前扩展文件的新实验库。

```sql
CREATE EXTENSION pgadj;
CREATE TABLE vertex(vid bigint PRIMARY KEY, label_id integer NOT NULL, prop text);
CREATE TABLE edge(eid bigint PRIMARY KEY, src bigint NOT NULL REFERENCES vertex,
                  dst bigint NOT NULL REFERENCES vertex, type_id integer NOT NULL);
INSERT INTO vertex SELECT i,1,i::text FROM generate_series(1,132) i;
INSERT INTO edge SELECT i,1,i+1,CASE WHEN i<=30 THEN 1 WHEN i=31 THEN 2 ELSE 3 END
  FROM generate_series(1,131) i;
SELECT pgadj.create_graph_index('social','vertex','edge','W64');
SELECT pgadj.graph_status('social');
SELECT pgadj.address(1,'W64');
SELECT pgadj.node('social',1) - 'edges';
SELECT * FROM pgadj.expand('social',1,'OUT',2);
SELECT count(*) FROM pgadj.expand('social',1,'OUT',3);
SELECT prop FROM vertex WHERE ctid=(pgadj.node('social',1)->>'visible_tid')::tid;
SELECT pgadj.rebuild_graph('social','C32');
SELECT pgadj.drop_graph_index('social');
DROP EXTENSION pgadj;
```

`pgadj.node` 返回用于验收的 JSONB，包括页号、槽号、标签、根 TID、当前可见 TID 与有序物理邻接。有效范围内的空槽或超过图高水位的可表示 VID 返回 NULL。越界或发现身份错误时抛出异常。`expand` 返回按方向和可选类型筛选后的行。自环物理写 IN、OUT 两项，BOTH 只取 OUT。平行边保留独立 EID。读取时先查 Dense 目录，再定位剩余稀疏组，只对匹配的方向与类型按快照回表。诊断函数 node 读取全部邻接。CTID 仅可在同一快照和受保护的布局中使用。

## 物理与事务约束

- 普通版接受 C32、W64，默认 C32。必须具备独立即时唯一的 VID、EID 约束或等价索引，点表和边表必须是两张不同的永久 Heap。保留主键和外键索引。建图按列名识别键，其他列由业务表维护。检查端点存在性。
- ID 必须为正数。label_id 范围 1–65535，type_id 范围 1–32767。C32 接受至 2³²−1，W64 的 EID 至正 bigint 最大值，VID 仍受 PG 物理块号限制。静态构建保护条件为 `max_vid <= 65536 + 4 × 顶点数`，异常跨度需先映射内部编号。`address` 只测寻址算术。
- 128 B 页头后，每槽 80 或 104 B。第一页数据从块 1 开始，VID 0 保留。每页末尾 16 B 独立位图存槽有效位，复用原有尾部空闲区。8–15 字节保留给点版本，16–23 和 24–31 分别为 RXD 与 Dense 引用。块 0 描述布局、高水位和关系身份。NODE 元页 nentries 记录顶点 Heap OID，数据页 nentries 记录页首 VID，owner 校验顶点 Heap OID。所有页面使用 PostgreSQL 缓冲区、内容锁和 Generic WAL。
- 每次整图构建写入未发布的新 Relation，失败由事务中止回收。已发布图使用 ALWAYS 触发器和 DDL 保护冻结写入。第四条物理邻接使稀疏集合整体外置。点、边根由 table_index_build_scan 提供，访问时统一调用 table_index_fetch_tuple 追踪 HOT 链并复核业务键。尚无多版本在线维护、属性覆盖、规划器扫描路径或 Cypher。
- 主库崩溃后若存在未发布文件，先 CHECKPOINT，再在无其他客户端的默认表空间实验库使用 `SELECT * FROM pgadj.recover_unpublished()` 预览。需要管理员、数据校验和、READ COMMITTED，并会锁定注册表和 pg_class。显式 true 会复核后通过 RelationDropStorage 安排提交时回收。A 控制布局需要双维护页，C 要求五个成员完整可验证、同图同代同事务且已中止，核验三个 Store 的长度、每个数据页头及页校验和。缺少任何证明、构建过早中断、非默认表空间或超过 100000 个事务的候选均保留，不自动清理。未验证备库和逻辑备份恢复。

## 阶段 C 的物理约定

- 新代页头的 stage 为 `0x080c0001`，拒绝用 B 格式打开。端点排序使用 PostgreSQL tuplesort，键顺序为 owner、type_dir、neighbor、eid、根 TID。排序临时键按网络字节序编码，持久化整数使用集群本机字节序。排序受 work_mem 限制，另有按当前阶段容量限制的单顶点暂存区。先物化子页并与排序输入逐项复核，再发布 NODE 引用。
- 128 B 页头，8064 B 载荷。RXD 与小 Dense 目录共用 9 档分配器，每页只用一种宽度。元页 count 保存数据页数。槽页 count 表示宽度，owner 表示槽数，nentries 与 reserved 分别保存分配和隔离位图。空闲提示只在构建器中存在，冷提示按页重新核验。引用由 block、slot、generation 组成，宽度分别为 4、2、2 B。
- RXD 槽头 16 B，分组目录项 8 B，组内按邻居、EID、TID 排列。超出 2048 B 时按类型合并两个方向的编码大小，最大类型整体迁出，并列选较小的类型 ID。剩余至多三条则保留 Inline。小目录项 24 B，当前最多 84 个方向组，一个方向组只有一张有序叶，C32 为 504 条，W64 为 336 条。超限原子拒绝。无多层树、在线扩容或分裂。
- 已发布代仅可整图替换与回收。分配、旧读者屏障、槽代递增和回绕隔离通过独立测试池验证。测试使用元页重量级锁串行保护分配与退休，注入接近上限的代号。没有给已发布图开放单槽释放或业务增量写入口。

## 代码入口

| 路径 | 职责 |
|---|---|
| src/storage/node.c | 寻址、编解码、构建回调、双向 Inline、快照可见性、测试故障 |
| src/storage/rxd.c | 端点排序、稀疏和稠密归属、编码、分组过滤 |
| src/storage/pool.c | 单尺寸级页面、分配位图、槽代保护、单叶读写 |
| src/storage/page.c | 统一页头、物理身份、Generic WAL、受限回收 |
| src/storage/store.c | 私有 Table AM，拒绝常规行扫描，处理维护回调 |
| src/access/binding.c | 两个 Index AM 绑定，控制构建和静态写保护 |
| sql/pgadj--0.8.0.sql | 目录、锁、依赖、构建、重建、检查与展开接口 |
| tests/accept.py、normal.py、node.py、rxd.py | 隔离实例、会话、计数、恢复与页级回归 |

下一阶段进入 0.8-D，完成大目录、多层 Dense 树、叶链、分裂与定点查找。当前结果仅评价静态物理索引正确性和指定查询的访问次数。
