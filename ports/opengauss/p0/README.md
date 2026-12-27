# pgadj · openGauss 7.0.0

本端口用于单节点、PG 兼容模式、64 位、8 KiB 页、启用 SPQ 的独立测试实例。服务端使用 C/C++、openGauss 调用方事务和 Ustore。仓库的 PostgreSQL 18 版本单独构建。

**只支持 X1Ref 和 EdgeRef。** 在专用空库中执行 [install.sql](install.sql)。旧脚本名 [install_edgeref.sql](install_edgeref.sql) 指向同一个入口，二者选一个执行一次。旧 EID 库及旧版 EdgeRef 库需要从业务数据重新导入。禁止原地切换旧库、导入物理引用或直接改写底表。

## 构建与安装

设置 `GAUSSHOME`、匹配的 openGauss 源码目录 `OG_SRC` 和 PostgreSQL 18 服务端头文件目录 `PG18_INCLUDEDIR`。两种构建都需要目标 openGauss 头文件。PG18 头文件仅用于共享 Cypher 前端。依赖与会话设置见 [P1-0](P1-0.md)。在本目录执行，替换动态库前先停止专用实例。

```bash
make check-architecture
make clean
make -j4 all plan
make install-plan
```

启动实例，设置 PGHOST、PGPORT、PGDATABASE 和 PGUSER，使用专用管理员连接执行下列命令。

```bash
gsql -X -v ON_ERROR_STOP=1 -f install.sql
gsql -X -v ON_ERROR_STOP=1 -f graph_plan.sql
```

计划版在需要优化的连接内先执行 `SELECT pgadj_p0.enable_graph_expand();`。若只用普通版，执行 `make install` 并仅安装 `install.sql`，跳过计划注册和启用操作。未启用计划节点时，Cypher 入口依然能完成原生多跳读取。

## 使用

默认图名为 lb，通用标签为 V。写入隔离级别为 READ COMMITTED。示例在事务中运行，结束时回滚。

```sql
BEGIN;
SELECT * FROM pgadj.cypher('lb','CREATE (a:V {kid:1})') AS t(v bigint);
SELECT * FROM pgadj.cypher('lb','CREATE (b:V {kid:2})') AS t(v bigint);
SELECT * FROM pgadj.cypher('lb',
  'MATCH (a:V {kid:1}),(b:V {kid:2}) CREATE (a)-[r:R {ts:42}]->(b) RETURN r.ts')
  AS t(ts bigint);
SELECT * FROM pgadj.cypher('lb',
  'MATCH (a:V {kid:1})-[r:R]->(b:V) RETURN b.kid,r.ts')
  AS t(kid bigint,ts bigint);
ROLLBACK;
```

- [属性、标签和 UBTree](P4-properties.md) 介绍原生列和类型字典。kid 是业务键，X1Ref 和 EdgeRef 仅在受保护的图及快照内有效。
- [存储约定](../../../docs/architecture/storage.md) 与 [P1-3 实现及验收](P1-3.md) 说明锁、搬迁、维护和回收。邻接诊断函数的边列名为 `edge_ref`。
- [执行器](../../../docs/architecture/executor.md) 与 [多跳计划](P1-1.md) 说明拓扑访问和物理算子。
- [P1-2 独立技术验证](P1-2.md) 无需随业务动态库安装。[架构原则 V1.1](../../../docs/architecture/design-principles.md) 约束所有服务端代码。

## 验收

设置 libpq 连接环境。每项写入测试使用独立空库，禁止在业务库执行。单独验证安装和存储可运行 `python3 tests/native13.py`，此项需要计划版。普通服务下运行 `tests/cypher.py`、`tests/p40_correctness.py`、`tests/p41_retarget.py`、`tests/p42_routes.py`、`tests/p43_locks.py`、`tests/p44_paths.py`、`tests/p44_update.py` 和 `tests/p4_properties.py`。这些 Python 脚本会创建、更新或清理各自的测试数据。

[Pokec Small 导入与上游 mgbench 校验](../../../benchmarks/cypher/mgbench/README.md) 使用另一份专用库。载入后可运行 `tests/graph_match.py`、`tests/graph_plan.py` 和 `tests/graph_sessions.py --disposable`。历史报告保留在 results 下，不能据此推断当前构建的性能。
