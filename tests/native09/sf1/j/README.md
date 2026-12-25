# 0.9-J 写入验收与复核

在仓库根目录执行 `python3 -B tests/native09/sf1/j/verify.py`。只需 Python 标准库，不要加 `-O`。它会核对已提交的输入和查询哈希、结果摘要、更新行数和语句计划，重新生成 `results/sf1.csv` 与 `results/updates.csv`。输入由两个版本的实测记录和既有 Neo4j Block 热测组成。后两列分别是 J 相对 I 的延时变化百分比、J 与 Block 的延时比。

## 重新采样

仅使用可丢弃的 PG18 实例。测试会真实写入和提交。统一入口为 `pgadj.cypher()`，Python 只负责测试驱动、计时和断言。线上模块用 `bash tests/build.sh normal` 编译，构建前指定 PG18_INCLUDE。I 版使用提交 `2a28c95`。

1. 按[上层说明](../README.md)的 SF1 加载、索引、模型和 CPU 配置启动实例。在没有执行过写入的库上运行新版本的 pg09 probe、pg09 bench 和 legacy09 bench。运行 `bind_suite.py write` 后执行 `tests/l5/bench_write.py pg09 10 sf1`。保存原始结果和模块 SHA256。独立的诊断组不能覆盖正式样本。
2. 在相应版本实例上设置 `PGADJ_CASCADE_DIAG=I` 或 `J`，再执行一次相同的写入驱动。D1 先用 EXPLAIN ANALYZE 在事务内执行后回滚，重新获取统计基线，再正常提交并检查 5 个顶点、23 条边和 15 个逻辑匹配。它会额外产生 WAL，仅用于分析。
3. 在 SF1 测试实例的 tests/l5 目录中，使用同一套 cluster.sh 和 tests/i 的 PYTHONPATH 运行 `attributes.py I` 或 `attributes.py J`。设置 `PGADJ_UNIFIED_REPLAY=I` 或 `J` 后调用 `tests/l5/cycon.py`。检查真实 Person、Comment、KNOWS 行值和 Heap TID。并发写入断言提交前后的值差，热点还要求所有返回值唯一。
4. SF1 额外批量测试按 I1、J1、J2、I2 顺序分别重启到指定二进制，执行 `batch.py`，参数为对应编号。四段取同一库互不重叠的相邻 Comment，逐轮验证全部属性值并抽查 TID。每项丢弃前两次，保留三次。J 另取一次回滚的执行计划。
5. 在两个版本上分别运行下列独立小库测试。脚本自建并清理实例，PG18_PREFIX 必须指向未安装扩展的原始 PostgreSQL 18。为两个版本使用同一份测试脚本，给 K_SMALL_LIB 指定对应版本编译的模块，给 L_EXTENSION_ROOT 指定扩展源码根目录。

```sh
J_VER=J J_OUT=/absolute/path/maint-J.json K_SMALL_LIB=/absolute/path/pgadj.so \
  taskset -c 0,1 bash tests/l5/small.sh j09
```

小库使用 10,500 个顶点和 5,450 条边，分别检查固定度数星形图、两种 Dense 关系与一组稀疏关系、快照、VACUUM、锁边界和常规索引对照。建库后运行 9 次单属性或 7 次批量更新，丢弃前两次。对照表上 EXPLAIN 的执行时间不含客户端提交。空间数组依次为 NODE、XD、Dense、顶点绑定索引、顶点 Heap、顶点全部索引、边 Heap、边全部索引、slot_history 总大小和两个退休队列总大小，单位均为字节。全部索引项已包含相应绑定索引，不能重复求和。

独立的 `tests/native09/run.sql` 在全新数据库中运行并回滚。原有 `bash tests/l5/regress.sh` 保留 29 组回归。测试驱动只对显式选择的 J 版本启用新增的计划计数断言。

额外复测按 I1、J1、J2、I2、J3、I3、I4、J4 顺序交替。并发测试每轮重启对应版本，运行 cycon.py 并把每次输出单独保存为 paired-编号.json。边复测使用上面的小库命令并额外设置 `PGADJ_EDGE_REPLAY=1`，每次从全新小库开始，5 个边更新用例各执行 31 次，丢弃前 6 次。每组均检查 64 行持锁与另一个不相交的 64 行更新的并发行为。配对以相同编号为准。

已提交结果按 I、J 分开归档。followup 文件内的 updates 为真实单行属性修改，batches 为 SF1 批量更新，complex 为首次并发运行，paired 为交替复测，d1 为独立级联诊断，maintenance 为独立小库。edges 文件另存 8 次边与锁复测。读取原始计时时注意 ns 和 ms 的区别，EXPLAIN 的定制字段以 us 和 bytes 标注单位。
