# pgadj P0 · openGauss 7.0.0 的原生邻接寻址验证

本目录是独立的存储实验，针对单节点、PG 兼容模式、8 KiB 页、64 位 openGauss 7.0.0。只在独立测试实例使用。原 PostgreSQL 18 代码、构建和磁盘格式不变。

## 四项能力

| 项目 | 实现 | 验证 |
|---|---|---|
| 物理引用直达 | C++ 通过 UHeapFetch 读取指定块和行指针，整个遍历使用调用语句的快照。每次遍历对每个用到的 Store 只打开一次关系 | 8 跳环形读取、跨页和回绕，三个邻接 Store 都没有索引 |
| 记录地址稳定 | 固定宽度、非空 bigint，按 TID 和 owner 更新，RETURNING 检查实际 TID。地址变化或记录缺失会中止事务 | 每次写检查位置，每个窗口核对全部物理引用和计数 |
| 快照与回滚 | X1、XD、Dense 由 Ustore 管理，无 slot_history 和 retired_aux | 同一语句更新后读取旧邻接，模拟 XD 迁移并删除旧行，独立会话验证 REPEATABLE READ、提交和回滚 |
| 争用与写放大 | 比较单热点和 32 个 Dense 叶块，比较同一 XD 中相邻和分散字段。使用 Ustore 事务槽和原生 WAL | 记录 TPS、平均时延、P50/P95/P99、等待、WAL/次、UNDO 状态。每个窗口检查有无丢写、错写和地址变化 |

**边界**　P0 只实现固定记录的读写与单条邻接的替换。数据是一个可预测的有向环，另有一个带 32 个叶块的热点目录。没有完整的业务边表、双端 EC、任意度数的展开、XD 自动扩容、Dense 树分裂、Cypher 或 mgbench 接入。不能把一次 replace_arc 当成一次 EC。写入通过 PL/pgSQL 和带物理 TID 条件的 Ustore UPDATE 完成，直接读取及遍历由 C++ 完成。

## 部署

1. 使用独立的 openGauss 7.0.0 单节点实例，确认 Ustore 已启用、undo_zone_count 非零、连接数有足够余量。96 并发使用 96 条常驻工作连接和 1 条观察连接，建议至少留 110 个可用连接并关闭该测试实例的线程池复用。只使用空的 PG 兼容测试库。不要覆盖已有实例的同名动态库。
2. 使用与目标实例匹配的头文件、C++ 工具链和库。以实例安装用户运行，设置 GAUSSHOME、PGHOST、PGPORT、PGUSER、PGDATABASE，确保本机 gsql 和 libpq 可以非交互连接。使用测试库管理员加载进程内扩展，并读取统计视图。脚本不收集密码。
3. 在本目录执行下列命令。bench.py 仅依赖 Python 3.8+ 标准库和目标实例的 libpq.so。不要使用 PostgreSQL 的 libpq 代替。

```bash
set -euo pipefail
export PATH="$GAUSSHOME/bin:$PATH"
export LD_LIBRARY_PATH="$GAUSSHOME/lib:${LD_LIBRARY_PATH:-}"
: "${PGDATABASE:?select a new disposable PG-compatible database}"
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -c 'SELECT version(); SHOW sql_compatibility; SHOW block_size; SHOW enable_ustore; SHOW undo_zone_count; SHOW max_connections;'
make clean
make
make install
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -f install.sql
gsql -X -d "$PGDATABASE" -v ON_ERROR_STOP=1 -f tests/smoke.sql
python3 tests/test_bench.py
python3 tests/bench.py --clients 1,32,96 --nodes 8192 --warmup 2 --seconds 10 --out p0-results.jsonl
```

smoke.sql 必须返回 checks_passed=14 及 remaining_vertices=0。测试夹具和迁移函数在事务结束时回滚。bench.py 需要空的 P0 schema，会一次性装入数据并保留结果供检查。脚本拒绝覆盖已有结果文件。重复完整测试请使用另一个新库和新结果路径。无需重新启动其他数据库。

## 物理布局

- VID 是调用方可见的逻辑标识。仅装载与测试前定位起点使用 vertex 的主键。X1Ref 在这个实验库内有效，编码为 31 位正整数记录标识、2 位 Store 编号、22 位块号和 8 位非零槽号。引用超过范围直接报错。TID 的槽号指向 RowPtr，Ustore 可以整理页内字节。读取时校验关系类型、页号、有效载荷长度与标识，拒绝错误引用。
- X1 包含 16 个 bigint，共 128B 有效载荷。前 6 项是 VID、保留的业务位置提示、标签、更新计数、XD 和 Dense 引用。后 10 项为 5 对邻接引用与 EID，当前使用第一对。XD 和 Dense 分别为 1536B 和 1024B。两者的前 4 项是标识、更新计数、邻居和 EID。Dense 根用第 1 至 32 号字存放叶引用。实验保留一个根节点，不实现通用树。
- pgadj_p0.walk(ref,hops,route) 返回终点 VID。route 为 -1 时走内联，0 时首跳走 XD，1 至 32 时首跳从节点 1 的 Dense 目录取指定叶。后续都走内联。pgadj_p0.word(ref,idx) 是零起始的定长字读取诊断接口。
- P0 的标识不删除或重发，禁止直接修改私有表、物理重写、复用已删除标识或跨库传递引用。校验标识无法保护同一物理位置重复使用同一标识的情况。生产版本需要代次和重建协议。没有把 ctid 当作永久业务 ID。
- 发行包开发头缺少 Ustore 内部类型，og7.h 将少量内部 ABI 声明集中管理。依据 [7.0.0 的元组布局](https://github.com/opengauss-mirror/openGauss-server/blob/2397a86f246a072012668abd83d5d5cf38edb254/src/include/access/ustore/knl_utuple.h#L144-L183) 和 [UHeapFetch](https://github.com/opengauss-mirror/openGauss-server/blob/2397a86f246a072012668abd83d5d5cf38edb254/src/gausskernel/storage/access/ustore/knl_uheap.cpp#L1096-L1156)。本地验证用 openGauss-Lite 7.0.0 build 2397a86f x86_64。编译断言不能替代跨构建 ABI 验证，其他构建需先核对符号与结构。禁止在生产实例加载。

## 如何解读结果

| case | 一次请求 | 要回答的问题 |
|---|---|---|
| walk8 | 起点引用已在客户端，8 跳加终点身份检查 | 原生直接遍历能否正确扩展 |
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

7.0.0 Lite 单用户模式通过 14 项检查，另测错误引用、8,192 点的全量物理引用和 8 跳、提交后重启读取以及再次更新回滚。此环境不允许创建服务所需的 Unix 套接字，测试环境使用单独的本地辅助函数为单用户进程分配 UNDO zone，没有修改内核。正常服务不需要这个辅助函数。并发驱动在 PostgreSQL 18 的临时替代数据模型上完成 1、4 并发控制流程验证。openGauss 多会话快照、热点吞吐、延迟及恢复仍需在常规实例验收。
