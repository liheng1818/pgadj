# pgadj 0.8-J4 复验说明

## 使用范围

以 PostgreSQL 18 的冻结图和管理员会话为前提。实验安装版本仍为 0.8.0，在全新的独立实例上安装。旧版 SNB 注册记录只保存统计量，在新实例中需要运行新版 `cypher/snb.sql` 注册标签、关系和列映射。没有提供生产环境的原地升级脚本。普通图仍调用 `pgadj.bind_cypher`，示例建表语句见 `tests/h/README.md`。

```sql
SELECT pgadj.cypher_bound('sfadj', $$
 MATCH (a:Person {id:$u})-[k:KNOWS]-(b)
 RETURN b.firstName AS friend, k.creationDate AS since
$$,'{"u":101}') -> 'bound' -> 'events';

SELECT pgadj.cypher_plan('sfadj', $$
 MATCH (a:Person {id:$u})-[k:KNOWS]-(b)
 RETURN b.firstName AS friend, k.creationDate AS since
$$,'{"u":101}',false);
```

`cypher_bound` 每次解析绑定，可单独检查语义。执行和诊断入口各自缓存计划，命中时不会重新调用 C Binder。诊断中的 `bound_now` 与 `cache_hit` 反映本次诊断入口的行为。属性的 `inline_candidate` 表示物理布局允许内联，实际命中、可见性和 TID 路径由执行层判断。SQL 入口遵循已有的管理员和冻结图限制。

## 实现来源与边界

复用 [Apache AGE 2c8be68](https://github.com/apache/age/tree/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e/src/backend/parser) 的解析状态创建和释放。移植 `cypher_transform_entity.c` 中的实体管理和向上查找函数，在 `src/cypher/age_scope.c` 与头文件中增加标量和绑定槽位。借鉴 `cypher_item.c` 的逐项聚合判断。许可和声明见 `src/cypher/LICENSE`、`NOTICE` 和各源文件。

`src/cypher/binder.c` 使用 pgadj 的图注册表、堆表 OID、列号、类型号、标签和关系 ID。它将作用域和解析结果作为与原始语法树配对的事件序列输出。没有采用 AGE 的 agtype、标签表连接或 VLE 执行逻辑。优化与生成 SQL 仍由 `cypher/planner.py`、`batch.py` 和 `snb.py` 完成。包含现有的 SNB 专用改写，并非任意 Cypher 均能由通用规划器执行。聚合、列表、映射和函数仅实现读查询子集，不提供完整的 openCypher 类型系统。语义通过的查询仍可能被后续规则拒绝。

## 离线复算

解压后从压缩包根目录执行。需要 Python 3.11 以上和 Pandoc。

```bash
sha256sum -c SHA256SUMS
cd pgadj-j4/tests/j4
python3 report.py build/report
diff ../../docs/J4.md build/report/pgadj-J4.md
```

## 源码构建和在线复验

在新的源码副本根目录运行，使用普通系统用户。需要 Linux、GCC、C++、PostgreSQL 18 开发头文件和 Debian 布局的安装目录、PL/Python3u、psycopg2、taskset、zstd、可用的 CPU 0 和 1，以及约 5 GiB 磁盘和约 2 GiB 临时排序空间。PL/Python 在其他前缀时另设 PLPY_PREFIX。SF1 输入为 `tests/i/manifest.json` 所列的 31 个 CSV.zst，压缩包不含数据集和服务端二进制。请使用较短的工作路径以便创建 Unix socket。不要关闭 Python 断言。

```bash
set -e
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
bash tests/j4/run.sh
(cd tests/i && python3 verify_input.py)
bash tests/i/run.sh init
for script in index recent properties setup gate; do
    bash tests/i/run.sh "$script.py"
done
bash tests/i/run.sh "$PWD/tests/j4/pair.py"
bash tests/i/run.sh "$PWD/tests/j4/prepare.py"
bash tests/i/run.sh "$PWD/tests/j4/recheck.py"
bash tests/i/run.sh stop
cp tests/i/build/{paired.json,paired-plans.json.gz,prepare.json,recheck.json} tests/j4/results/
cp tests/i/results/{gate.json,checksums.txt,storage.json} tests/j4/results/
(cd tests/j4 && python3 report.py build/report)
```

`init` 创建独立实例并导入两张 heap 表。装载期排序表空间位于 /dev/shm，计时连接将 temp_tablespaces 设回默认。中途退出可用 `bash tests/i/run.sh stop` 停库并校验。测试目录会保留临时数据库。不同服务器、数据版本或索引参数下，归档的空间和计划一致性断言可能失败，应先核对输入和环境。

`reference/` 内三个文件逐字取自 575b70a 的 cypher 目录，其他共用文件与当时相同。测试仅在当前后端的 pg_temp 里注册旧版入口。正式扩展不依赖该目录。旧版和新版读取同一份 J4 注册记录，这样可以固定数据和统计条件。两者都使用 J 阶段的 AGE 派生 C 解析器，旧版忽略新增映射，继续使用 Python 中的旧规则。

`paired.json` 的每行按查询、参数序号、先执行方（0 为 J）、J 纳秒、J4 纳秒、已核对结果摘要排列。程序对两边分别断言一致后保存一份摘要。`prepare.json` 的前五列与其一致，使用测试专用函数清除计划缓存，从调用 dispatch 开始，到获得未迭代的结果生成器为止。该项包含元数据访问和 SPI prepare，未计入查询主体和网络。

`recheck.py` 以本次主测中变化超过 5% 的三项为固定回归集合，保存 4 轮预热和 32 轮交替配对结果，双方各先执行 16 次。若重测时超过 5% 的集合发生变化，应独立记录变化后的复测范围和结论。报告生成器的验收断言针对这次归档的证据。
