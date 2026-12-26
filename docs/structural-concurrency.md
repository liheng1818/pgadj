# pgadj 结构写并发优化与短测试

本地实验版基于 pgadj 0.9.0 和 PostgreSQL 18。使用新数据库安装随源码提供的扩展 SQL。未提供对已有扩展实例的自动升级脚本。测试范围为合成小图和原生回归，无 LinkBench 性能结论。

## 改动与限制

| 范围 | 本次实现 | 保留限制 |
|---|---|---|
| P0 绑定检查 | 在可能使关系缓存失效的目录查询之后，再读取触发器描述符。原生和 SQL 检查失败均提供上下文，仍然拒绝写入 | 原来 16 并发出现的 missing frozen guard 在短测试中未复现，不能确认唯一根因 |
| P0 编号分配 | 创建图时用真实最大 VID、EID 初始化按代次独立的两个序列，随 NODE 表删除。新节点标签使用实际 VID 查找。显式导入在排他保护下推进序列 | 回滚会留下空号，VID 仍受预留范围限制。显式导入的单页临时表也使用排他保护。若两个序列都不存在，兼容路径仍用高水位和图排他锁创建实体 |
| P0 单边写 | 对单行、已绑定端点的有向 CREATE 和 MERGE，先获取图共享锁，按升序锁定去重后的顶点行，再锁已有边行。重新获取 READ COMMITTED 快照，重绑并检查目标。相同缺失边的第二个 MERGE 复用胜出方的 EID | 无副作用的前置节点 MERGE 只在命中时参与快速路径。普通 CREATE 仍允许平行边 |
| P1 点和边删除 | 支持单条物理删边、单个孤立节点删除。拒绝悬空关系。删除与建边冲突时重新检查端点和邻接 | 多目标、DETACH DELETE 等继续走原有排他保护 |
| P1 节点新增 | 支持单独 CREATE 节点和 MATCH、SET、WITH、CREATE 的单节点计数器模式 | 共享同一个业务计数器的事务仍按计数器行串行 |
| P2 邻接存储 | 删除跨整批写入的 NODE 第 0 页分配锁。RXD 和 Dense 分别在需要槽位或页面时加锁并刷新物理长度。单页写入后即释放，连续建树保留一段连续分配保护 | 同一 VID 的邻接根发布仍然互斥。未拆分同一节点下按关系类型、方向独立提交的根，也未实现无锁分配 |

图级锁的共享模式仍协调旧路径。若发现必须降级且无法立即升级，或锁后发现目标已变化，会返回 SQLSTATE 40001。调用方应回滚并重试整个事务。多语句事务仍应按统一顺序访问资源并考虑死锁重试。语句执行前的准备阶段不进行实际写入。

## 源码入口

- [写入与编号](../src/cypher/gx_write.inc)、[结构写和重读](../src/cypher/gx_write_struct.inc)、[行锁和升级](../src/cypher/gx_write_lock.inc)
- [绑定检查](../src/storage/expand.inc)、[写入和邻接发布](../src/storage/mutation.inc)、[物理池](../src/storage/pool.c)、[Dense 分配](../src/storage/dense.c)、[叶页重用](../src/storage/dense_edit.inc)
- [图创建与序列](../sql/pgadj--0.9.0.sql)、[新并发测试](../tests/native09/structural_concurrency.py)

## 复现短测试

使用隔离的 PostgreSQL 18 实验实例和具有扩展管理权限的测试账户。以下命令从源码根目录运行，需要 PGXS、Python 3 和 psycopg2。选择与测试实例对应的 pg_config，按本仓库构建说明先安装到该实例。确保 PGHOST、PGPORT 和 PGUSER 指向测试实例，使用三个全新的库名。脚本不会连接 Neo4j。

```bash
make -j3 with_llvm=no
make install with_llvm=no
createdb cw_native
createdb cw_mvcc
createdb cw_struct
psql -X -v ON_ERROR_STOP=1 -d cw_native -f tests/native09/run.sql
PGDATABASE=cw_mvcc python3 tests/native09/mvcc.py
PGDATABASE=cw_struct python3 -u tests/native09/structural_concurrency.py
```

原生回归中两处断言从假定“回滚后下一个 VID 恒为 3”改为按唯一业务键查 VID，再核验底表边的起点和终点。该变化保留了方向和数据检查，并适应序列跳号。

新脚本用 2,400 个初始顶点、1,800 条关系和两个稠密端点。双会话用 pg_blocking_pids 核对冲突，用第二个事务在第一个提交前完成并检查实际图锁模式来验证并行性。附加 16 会话各 8 次 MERGE，期间触发 ANALYZE，再检查 64 个不同 EID。单独进行两组共 24 次稠密端点写入，对照底表的 EID、邻点和可见 TID。测试只判断正确性，不为发布环境提供吞吐或稳定性保证。
