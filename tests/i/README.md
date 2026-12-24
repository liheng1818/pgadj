# pgadj 0.8-I 复现说明

实验环境为 Linux x86-64、PostgreSQL 18.7、8 KiB 页面。仅用于隔离的管理员测试库，使用冻结的点、边 heap 与三个原生 Store。保留开发版本号 0.8.0，不能在有相同版本的实例中直接升级。不要给普通用户授予这些入口的执行权限。SNB 的表名、视图、图名、类型、边唯一性和 ID 区间采用固定映射。写入与并发更新不在本次验证范围内。

## 离线核验

在压缩包根目录校验文件后进入源码。需要 Python 3.11 和 Pandoc。保留 Python 断言。脚本对比所有输入的结果摘要并重算两张 CSV、Markdown 和 HTML。不同 Pandoc 版本生成的标签可能略有差异。

```bash
sha256sum -c SHA256SUMS
cd pgadj-i/tests/i
python3 report.py build/report
diff ../../docs/I.md build/report/pgadj-I.md
```

`results/e10.csv` 是 0.7.9-E10 配对测试的新版正式样本，来自 `results/paired.csv`。`results/block.csv` 是之前磁盘对照中 Neo4j Block 的正式样本，来自 `fair/neo-steady.csv`。`neo-answers.json` 保留原始规范化参考结果。IS4 的列顺序、IC13 断路、列表内部次序和同分并列按 `check.py` 处理。G1–G12 为附加专项。`results/h` 只保留旧 H 入口的独立回归证据。

## 单独验证语法前端

从源码根目录执行。需 PostgreSQL 18 的 Debian 目录布局、服务器头文件、Python psycopg2、C 编译器、Flex、Bison、m4 和 sha256sum。使用同一台机器中的干净 PostgreSQL 安装，以下路径可调整。测试仅在新建的空集群中加载探针、解析项目模板并退出。无须 SF1 数据和 AGE 扩展。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
bash tests/i/age_stock.sh
```

`tests/i/age` 来自 V7 实验归档，包含 Apache AGE 的代码、LICENSE 和 NOTICE。`age/stock/cypher_gram.y` 与 `age.sha256` 列出的前端文件取自 [Apache AGE 2c8be68](https://github.com/apache/age/tree/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e)。使用原始规则重新生成语法分析器，调用 `parse_cypher`。归档的 `age/src/backend/cypher_gram.y` 保留了 V7 对 simple_path 的修改，跳过 AGE 专属的 VLE 构造。`bridge.c` 是实验用的简化节点分配与诊断输出，本轮增加了函数名和参数输出。`bind.c` 是 pgadj 早期绑定器，探针不执行它生成的语句。`age_stock.py` 与 `age_probe.py` 对应两套语法规则。它们都不链接进 pgadj。G3 的观察值在两个结果文件的 `diagnostic_ast` 中。

## 从头导入 SF1 与热测

以下命令也从源码根目录执行。使用可访问 CPU 0、1 的普通系统用户，工作目录应足够短以容纳 Unix socket。还需 C++、zstd、taskset、PL/Python3u 和约 5 GiB 可用磁盘，建库时需在 /dev/shm 为排序临时文件留出约 2 GiB。安装前缀下应包含 `lib/postgresql/18` 和 `share/postgresql/18`。如果 PL/Python 在别处，另设 `PLPY_PREFIX`。输入目录放 31 个 `名称.csv.zst` 文件，格式、行数和解压后摘要见 `manifest.json`。只在新的源码副本上跑，因为会更新 results。包中不附数据库程序或完整数据集。

```bash
set -e
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
(cd tests/i && python3 verify_input.py)
bash tests/i/age_stock.sh
bash tests/i/run.sh init
for script in index recent properties setup gate; do
    bash tests/i/run.sh "$script.py"
done
bash tests/i/run.sh check.py check
bash tests/i/run.sh check.py plans
bash tests/i/run.sh check.py bench
bash tests/i/run.sh extra.py
bash tests/i/run.sh probe.py
bash tests/i/run.sh stop
cp tests/i/build/{plans,hot}.json tests/i/results/
(cd tests/i && python3 report.py build/report)
```

`init` 创建私有 PG18 副本，编译扩展、生成 PL/Python 安装 SQL 并载入两个 heap。`index.py` 建原生索引，`recent.py`、`properties.py` 建属性索引。`setup.py` 执行 `cypher/snb.sql`，初始化冻结图统计并绑定 SNB 模型。`gate.py` 对比函数扫描和三条自定义扫描。额外探针在计时外运行。若脚本中断，用 `bash tests/i/run.sh stop` 停库。停库会校验页面，保留临时实例以供排查，排序临时表空间的路径记录在 `tests/i/build/tmpdir`。

## 查询入口

例如，在 setup 后、stop 前，在私有实例中运行下列查询。其余模板见 `tests/h/queries`。诊断时将 `pgadj.cypher` 改成 `pgadj.cypher_plan`，第四个参数传 true 会实际执行内部查询。

```sql
SELECT * FROM pgadj.cypher(
  'sfadj',
  $$MATCH (u:Person {id:$u})-[:KNOWS*1..3]-(x)
    WHERE x<>u WITH DISTINCT x RETURN count(*)$$,
  '{"u":10995116277794}'::jsonb
);
```

原有通用 H 入口依然使用 `pgadj.bind_cypher`。专用 SNB 入口复用同一个解析器，使用已登记的绑定元数据选择语义与改写规则。可运行读模板并不等于完整实现 openCypher。
