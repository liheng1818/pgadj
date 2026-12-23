# pgadj 0.8-B · Native Node Store

PostgreSQL 18 静态图索引实验。原生内核保持不变。vertex、edge 仍是普通持久化 Heap。两个 pgadj_bind 索引的构建回调把根 TID 和双向邻接写进独立的 NODE Relation。RXD 和 DENSE 本阶段仅有元页。设计原稿位于 `docs/pgadj-0.8-design.md`，0.7.9-E10 冻结哈希见 `docs/E10.lock`。当前证据与逐项清单位于 `results/B/`，上一级的结果为 A 阶段历史记录。

**限隔离实验实例，使用全新数据库。** 需要管理员权限，注册数据库级 DDL 事件触发器。A、B 的扩展 SQL 均使用研发版本 0.8.0，未提供原地升级脚本或混用旧动态库的兼容性。旧库先用旧版解除图绑定，再在新实验库用业务表重建。禁止以旧版库文件直接替换新版。

## 在全新临时实例复测

需要 Linux、Bash、cc、binutils、Python 3、psycopg2、PostgreSQL 18 与同版本开发头文件。使用 Debian 安装布局、8 KiB 页、131072 块每段。以下脚本各自复制 lib 和 share 到项目 build 下的短路径，新建 Unix socket 隔离实例，并在退出时删除该临时实例。请以普通用户串行执行。需要支持稀疏文件的文件系统。故障注入只应用于脚本创建的临时库。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export LC_ALL=C
bash tests/run.sh normal
bash tests/run.sh lab
bash tests/run.sh node
```

- normal 不含故障注入符号，执行 A11、B11。输出 `build/normal.json`。
- lab 在测试二进制中启用 A 阶段控制页布局，复测 A01–A10、A12。输出 `build/passed.json`。
- node 使用同一测试编译选项，执行 B01–B10。输出 `build/node.json`。仅在 B01 中打开限定向量的稀疏分段夹具。
- 脚本对新建实例执行立即停机、WAL 恢复和离线校验。以退出码为准，失败时看 `build/progress.json` 和 `build/last-server.log`。
- 已附 PGXS Makefile，验收采用 `tests/build.sh` 和私有 PostgreSQL 18.7 安装目录。测试不会写入系统 PostgreSQL 目录。
- 仅核对发布包中的记录与散列时，运行 `python3 tests/verify_b.py`。它不连接数据库，不重跑用例。`tests/verify.py` 仅检查历史 A 记录。

## SQL 示例

适用于已经安装当前扩展文件的新实验库。

```sql
CREATE EXTENSION pgadj;
CREATE TABLE vertex(vid bigint PRIMARY KEY, label_id integer NOT NULL, prop text);
CREATE TABLE edge(eid bigint PRIMARY KEY, src bigint NOT NULL REFERENCES vertex,
                  dst bigint NOT NULL REFERENCES vertex, type_id integer NOT NULL);
INSERT INTO vertex VALUES (1,1,'x'), (2,1,'y');
INSERT INTO edge VALUES (1,1,2,1);
SELECT pgadj.create_graph_index('social','vertex','edge');
SELECT pgadj.graph_status('social');
SELECT pgadj.address(1,'C32');
SELECT pgadj.node('social',1);
SELECT * FROM pgadj.expand('social',1,'OUT',1);
SELECT prop FROM vertex WHERE ctid=(pgadj.node('social',1)->>'visible_tid')::tid;
SELECT pgadj.rebuild_graph('social','W64');
SELECT pgadj.drop_graph_index('social');
DROP EXTENSION pgadj;
```

`pgadj.node` 返回用于验收的 JSONB，包括页号、槽号、标签、根 TID、当前可见 TID 与有序物理邻接。有效范围内的空槽或超过图高水位的可表示 VID 返回 NULL。越界或发现身份错误时抛出异常。`expand` 返回按方向和可选类型筛选后的行。自环物理写 IN、OUT 两项，BOTH 只取 OUT。平行边保留独立 EID。当前检查型接口会核对全部 Inline 根，再过滤方向和类型。CTID 仅可在同一快照和受保护的布局中使用。

## 物理与事务约束

- 普通版接受 C32、W64，默认 C32。必须具备独立即时唯一的 VID、EID 约束或等价索引，点表和边表必须是两张不同的永久 Heap。保留主键和外键索引。建图按列名识别键，其他列由业务表维护。检查端点存在性。
- ID 必须为正数。label_id 范围 1–65535，type_id 范围 1–32767。C32 接受至 2³²−1，W64 的 EID 至正 bigint 最大值，VID 仍受 PG 物理块号限制。静态构建保护条件为 `max_vid <= 65536 + 4 × 顶点数`，异常跨度需先映射内部编号。`address` 只测寻址算术。
- 128 B 页头后，每槽 80 或 104 B。第一页数据从块 1 开始，VID 0 保留。每页末尾 16 B 独立位图存槽有效位，复用原有尾部空闲区。引用域暂为零。块 0 描述布局、高水位和关系身份。NODE 元页 nentries 记录顶点 Heap OID，数据页 nentries 记录页首 VID，owner 校验顶点 Heap OID。所有页面使用 PostgreSQL 缓冲区、内容锁和 Generic WAL。
- 每次整图构建写入未发布的新 Relation，失败由事务中止回收。已发布图使用 ALWAYS 触发器和 DDL 保护冻结写入。第四条物理邻接会中止整次构建。点、边根由 table_index_build_scan 提供，访问时统一调用 table_index_fetch_tuple 追踪 HOT 链并复核业务键。尚无多版本在线维护、属性覆盖、规划器扫描路径或 Cypher。
- 主库崩溃后若存在未发布文件，先 CHECKPOINT，再在无其他客户端的默认表空间实验库使用 `SELECT * FROM pgadj.recover_unpublished()` 预览。需要管理员、数据校验和、READ COMMITTED，并会锁定注册表和 pg_class。显式 true 会复核后通过 RelationDropStorage 安排提交时回收。A 控制布局需要双维护页，B 要求五个成员完整可验证、同图同代同事务且已中止，核验 NODE 长度和每个数据页头及页校验和。缺少任何证明、构建过早中断、非默认表空间或超过 100000 个事务的候选均保留，不自动清理。未验证备库和逻辑备份恢复。

## 代码入口

| 路径 | 职责 |
|---|---|
| src/storage/node.c | 寻址、编解码、构建回调、双向 Inline、快照可见性、测试故障 |
| src/storage/page.c | 统一页头、物理身份、Generic WAL、受限回收 |
| src/storage/store.c | 私有 Table AM，拒绝常规行扫描，处理维护回调 |
| src/access/binding.c | 两个 Index AM 绑定，控制构建和静态写保护 |
| sql/pgadj--0.8.0.sql | 目录、锁、依赖、构建、重建、检查与展开接口 |
| tests/accept.py、normal.py、node.py | 隔离实例、会话、计数、恢复与页级回归 |

下一阶段按原设计进入 0.8-C，先实现 RXD，验证第四条邻接的外置与双向一致性。
