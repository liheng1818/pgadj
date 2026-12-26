# RXD 写入与回收回归

使用 PostgreSQL 18、psycopg2 和已安装的 pgadj。每个脚本使用单独的空测试库，测试会提交。使用有权创建扩展的测试账号，从仓库根目录运行。

```bash
set -e
for test in edge_create rxd_concurrency rxd_reuse rxd_claims rxd_counters rxd_distribution rxd_manager structural_concurrency mvcc; do
    db="pgadj_${test}_$$"
    createdb "$db"
    PGDATABASE="$db" python3 "tests/native09/$test.py"
    dropdb "$db"
done
```

- `edge_create.py` 对照原始 EC 和带属性的 CREATE。在端点重新检查后，只将单条新边紧邻的单个常量或参数赋值写入可空的 bigint 映射列。保留逻辑 SET 计数，检查依赖新边的表达式和属性补丁仍走独立写入路径。
- `rxd_concurrency.py` 先锁住回收表，验证排队的申请者没有持有 RXD 池第 0 页排他锁。随后保留一个旧快照，让 16 个连接并发扩页和写入。对照边表验证两个方向、可见 TID、提交和回滚。
- `rxd_reuse.py` 检查未选中的候选行仍可被其他事务锁定，回滚恢复领取记录。覆盖候选过期、队列行被锁定、VACUUM 和旧快照期间的读取。
- `rxd_claims.py` 锁住前 64 个候选，核对两个端点都能使用后面的槽位。
- `rxd_counters.py` 以旧快照阻止复用，再释放快照并核对计数。
- `rxd_distribution.py` 积累一批可用槽位，让 32 个写连接同时更新同一宽度的邻接，要求至少 95% 的申请复用旧槽位。该阈值只用于此固定数据集。
- `rxd_manager.py` 从空队列开始用 32 个连接执行原始 EC，再在同一条语句中修改 64 个端点，检查批量退休、保存点回滚和旧快照。

## 分配与回收

1. 同一笔图写入先在内存里收集退休的 RXD 槽位，每满 32 个或写入结束时批量写入原有的 `pgadj.retired_aux`。退休记录与邻接根在同一事务内提交。Dense 分配路径不变。
2. 按数据库、RXD 关系、代际和槽位宽度共享候选队列。某个写连接沿 `retired_class` 索引按 `(retired,block,cell)` 顺序一次读取至多 64 条，只分发已越过 MVCC 回收边界的前缀。余量不超过 16 条时可提前补充，其他写连接仍可领取。到达末尾或完成 32 批后回看队首。
3. 每次最多试两个共享候选。候选只含 TID，不拥有槽位。实际领取时重新检查代际、类型、宽度和 MVCC 边界，由 `FOR UPDATE SKIP LOCKED` 和事务性 DELETE 取得至多一个槽位。队列正忙或连续失效时，按索引顺序另查至多 128 个候选，允许回到队首再查一次。一个端点未命中不影响另一个端点。
4. 在数据页锁内核对槽位和占用位，递增槽位版本，沿用 Generic WAL。版本耗尽的槽位不再复用。事务回滚恢复被领取的退休记录，后续扫描可重新发现它。未领取的候选始终留在表内。
5. 无法领取时检查同宽度页的空位提示，再检查原有的页尾范围。只有扩页需要第 0 页排他锁。长快照、写入刚启动或槽位宽度变化都可能需要新空间。复用不会缩小既有文件。

共享队列使用 PostgreSQL 18 的命名动态共享内存，无需修改 `shared_preload_libraries`。队列和统计共用 4096 个位置，哈希冲突会替换旧提示并重置该位置的计数。数据库重启会丢弃全部提示和计数。持久化表、索引、页格式和 WAL 格式不变。更新动态库后重启测试实例，避免混用版本。

## 统计

在新版本的观察连接里用有权限的测试账号执行以下命令。函数仅在本连接内存在，读取当前数据库中各写连接的合计值。计时前后在同一实例取两次结果，按代际、关系和宽度计算差量。新出现的规格以 0 为起点，计数倒退时应重测。

```sql
\i tests/native09/rxd_stats.sql
SELECT g.name,s.* FROM pg_temp.rxd_stats() s
JOIN pgadj.registry g USING (rxd,generation) ORDER BY g.name,s.width;
```

- `requests` 为申请次数。`reused` 指成功覆盖旧槽位的次数，`bitmap_allocations` 指使用页内空位的次数，`extensions` 指新页首槽次数。没有中途报错且写入已停止时，三者之和应等于申请次数。
- `cached_claims`、`direct_claims` 分别统计共享提示和直接检索的成功领取，扣掉 `exhausted` 后可与 `reused` 核对。`probe_misses` 和 `refills` 分别是提示未命中和尝试补充的次数。
- `retired` 记录进入退休流程的槽位数。统计包含随后回滚的物理操作。计算已提交的领取量与退休量之比时，单独采集回收表删除量和插入量，剔除其他负载，并核对表内实际行数变化。
- 默认关闭附加诊断。排查时可在各写连接执行 `SET pgadj.rxd_diagnostics=on`，观察 `inspected`、`stale`、`horizon_rejects`。这些计数覆盖批量筛选及提示失败后的抽查，不代表互斥的失败原因。不要在正式性能测试中开启。
