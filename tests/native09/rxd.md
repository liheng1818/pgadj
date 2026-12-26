# RXD 写入与回收回归

使用 PostgreSQL 18、psycopg2 和已安装的 pgadj。每个脚本使用单独的空测试库，测试会提交。使用有权创建扩展的测试账号，从仓库根目录运行。

```bash
set -e
for test in edge_create rxd_concurrency rxd_reuse structural_concurrency mvcc; do
    db="pgadj_${test}_$$"
    createdb "$db"
    PGDATABASE="$db" python3 "tests/native09/$test.py"
    dropdb "$db"
done
```

- `edge_create.py` 对照原始 EC 和带属性的 CREATE。在端点重新检查后，只将单条新边紧邻的单个常量或参数赋值写入可空的 bigint 映射列。保留逻辑 SET 计数，检查依赖新边的表达式和属性补丁仍走独立写入路径。
- `rxd_concurrency.py` 先锁住回收表，验证排队的申请者没有持有 RXD 池第 0 页排他锁。随后保留一个旧快照，让 16 个连接并发扩页和写入。对照边表验证两个方向、可见 TID、提交和回滚。
- `rxd_reuse.py` 检查未选中的候选行仍可被其他事务锁定，回滚恢复领取记录。覆盖候选过期、队列行被锁定、VACUUM 和旧快照期间的读取。

## 分配规则

普通 RXD 分配依赖数据页锁和事务性回收。扩页时在第 0 页锁内核对已发布的长度，若有新页则解锁后重试。创建新页时第一个槽位与页头和池长度在同一条 Generic WAL 记录中发布。Dense 的连续页预留路径保持原样。

每个后端按池、代际和宽度缓存候选行的物理位置。沿现有 `retired_class` 索引按 `(retired, block, cell)` 分批前进，每批最多 64 条。后端使用不同批长和候选顺序，在到达末尾或完成 32 批后回看队首。缓存可以随时丢弃。

一次申请最多探测两组，每组最多 8 条提示。领取时重新核对当前行的代际、类型、宽度和 MVCC 安全边界，以 `FOR UPDATE SKIP LOCKED` 锁住至多一行，使用同一条 SQL 删除并返回槽位。只有 DELETE 返回的块号和槽号才可交给页内校验。即使 VACUUM 后原来的物理位置已被新行占用，也要对新行重新判断。未命中时使用页内空位或扩页。长快照及高竞争会增加临时空间需求。

SQL 对象、页布局及槽位版本规则保持不变。更新扩展后应确保所有测试连接均使用同一版动态库。比较性能时保留原始 EC 查询，并同时观察每秒吞吐、第 0 页等待数、回收表活行和死行、RXD 文件增长及长快照。
