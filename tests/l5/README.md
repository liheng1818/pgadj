# pgadj 0.8-L5 写入和回收验证

L5 历史报告校验构建时的 Makefile 和源码指纹。复核原始计时请使用 [e76f214](https://github.com/liheng1818/pgadj/tree/e76f214c45fe9b6887a7b09469e3161ee8fe1a41) 的源码和记录。当前发行构建与接口验证见[原生 Cypher 说明](../../docs/cypher-api.md)。

使用 PostgreSQL 18 的独立实验安装。主程序为 C 扩展。SQL 入口接收 Cypher 原文和参数，Python 负责发起测试、核对结果和汇总。用新集群创建扩展。本版新增 retired_aux 队列，扩展了定位日志元数据和可复用的物理块寻址规则。没有旧实例的就地升级脚本。

## 七组验收

| 优先级 | 模块 | 用例与边界 |
|---|---|---|
| P0 | 批量更新 | bulk5.py 持有旧快照更新万点，释放后 VACUUM，两次清理给可见性图和 AM 回调留出机会。重复四批，逐条比对 ctid 与 VID 定位，核对物理长度 |
| P0 | 级联删除 | scopes.py 验证去重只作用于副作用，RETURN 仍保留输入行数。bench_write.py 另有官方 D1 的 EXPLAIN ANALYZE 回滚探针 |
| P0 | 并发写 | scopes.py 分离路径可同时推进，共享端点等待后重算。cycon.py 在 SF1 原有 Person 与 KNOWS 上检测丢失更新。读前缀后支持一个 SET 或 REMOVE，写锁顺序确定，目标漂移或升级失败返回 40001 |
| P1 | Dense | spans.py 覆盖普通与压缩键的插入、替换、删除、分摊和旧根。local.py 检验单页与成对页、环、多重边。layers.py 沿用 K 版对直达降级的断言 |
| P1 | 可复用空间 | recycle5.py 检查旧快照、回滚、崩溃恢复、128 次迭代和 87 个关系组的大目录。旧页须等全局快照安全边界通过。普通 VACUUM 仍用于清理 Heap 与恢复内联标识 |
| P1 | 写入语义 | semantic.py 涵盖参数对象、列表、SET +=、空输入、多输入 MERGE、重复键及未知字段原子失败。tck5.py 从固定的 openCypher 提交读 13 个场景，按原文执行，校验主结果和关键副作用 |
| P0 | 绑定校验 | guards.py 分别改坏图注册表的表结构签名、文件标识与绑定索引，验证受管写入和 Cypher 写入都安全拒绝并能在回滚后恢复 |

运行事务前先在会话执行 LOAD 'pgadj'。写入口只开放给管理员，要求 READ COMMITTED。下面的语句使用测试模型。在真实图中替换为已经注册的标签与列。

```sql
SELECT * FROM pgadj.cypher_write(
  'sfadj',
  $$UNWIND $rows AS row MATCH (p:Person {id: row.id})
    SET p.lastName = row.name RETURN p.id, p.lastName$$,
  '{"rows":[{"id":101,"name":"Wang"},{"id":102,"name":"Chen"}]}'::jsonb
);
```

字段只能来自顶点和边映射。MERGE 支持单一创建目标，新边的两端必须已绑定。匿名目标用临时符号识别匹配。多输入 MERGE 按输入顺序逐行执行，以保证后续键能匹配前面刚写入的对象。SET += 可用字面量或参数映射，先评估映射中的值，空值移除属性，省略字段保持原值。大规模更新同列同值合批，异值尚未实现一次性向量写入。

## 运行方法

准备一个可复制且未装 pgadj 的 PG18 前缀、开发头文件、C/C++ 工具、Python 3、psycopg2、zstd 和 pandoc。设置 PG18_PREFIX、PG18_INCLUDE、SF1_DIR 和 OPENCYPHER_ROOT。最后一个目录指向 openCypher 仓库的 007895aff5f33097d67b2e48a0a2babd6bd18590 提交。脚本在 tests/l5/build 中创建私有实例。集成测试用 CPU 0 和 1、可写的 /dev/shm 排序空间和不少于约 3.5 GiB 的磁盘空间。

使用新工作副本，运行时会重写 results 中的输出文件。部分验收会立即关闭脚本创建的临时 PG 进程，重启以检查 WAL。

```bash
bash tests/build.sh normal
cd tests/l5
bash regress.sh
bash sf1.sh
bash build/cluster.sh isolate.py
bash build/cluster.sh cycon.py
bash build/cluster.sh bench_write.py pg 1 plan
bash build/cluster.sh stop
```

如需复现同底库对照，在另一个新的空测试目录中设置 L4_SO 为已验证的 L4 二进制路径，再执行 bash sf1.sh。脚本以已记录的 SHA-256 校验版本。重新编译的二进制可能不同，应在独立工作副本记录相应的指纹。pair.sh 仅接受无路由版本、无退役条目且绑定日志仅有元页的底库，先停库和检查校验和，随后制作离线压缩文件并按 L4、L5、L5、L4 的顺序还原四次。仅清空测试脚本自行创建的 build/data。不要指向其他数据目录。

## 复核资料

- 原始输入校验和与数据库版本见 results/source.log 和 results/versions.json。L5_load_so 记录底库构建时的库，L5_so 记录最终计时库。候选到最终版本之间修改的是增量写入时的退役与降级路径，以及写入绑定校验。
- results/control 存放同底库 L4，results 主目录存放同底库 L5。逆序复测在 results/mirror/L5 和 results/mirror/L4。results/first 是首轮候选的独立运行。results/paired 是共用 C 校验之前的同底库 L5 测试。最终版 D1 计划和两种传参诊断在 results 主目录。Neo4j Block 证据复用 tests/k、tests/l3 与 tests/l4。数据文件和数据库二进制均不随源码分发。
- 在交付的源码树 tests/l5 下执行 python3 report.py build/reports，按当前源码指纹、模板哈希、数据规模、操作顺序、计数、回归状态与磁盘校验和复核报告。完整驱动、全量 TCK、长稳写入和任意中止页的垃圾回收仍在验证范围之外。
