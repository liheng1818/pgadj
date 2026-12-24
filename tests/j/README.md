# pgadj 0.8-J · 构建与复验

本阶段引入 Apache AGE 派生的原生 C 解析器，保留原有的 PostgreSQL 18 物理索引和图执行器。实验版安装号仍为 0.8.0，使用全新隔离数据库。主库、冻结图、管理员和非 SERIALIZABLE 快照的限制仍然适用。请勿在已有同版本实例中直接覆盖安装。

## 使用

```sql
CREATE EXTENSION pgadj;
SELECT pgadj.cypher_ast($$
  MATCH p=shortestPath((a)-[:KNOWS*1..3]-(b))
  RETURN length(p) AS distance
$$);
```

仅检查语法和逻辑树无需 AGE、PL/Python、图注册表项或数据。实际查询沿用 `CREATE EXTENSION plpython3u` 和 `CREATE EXTENSION pgadj_cypher`。小图建表、绑定和执行例子见 `tests/h/README.md` 的第一个 SQL 代码块。可在 `pgadj.cypher_plan` 的结果中检查 `frontend`、`parsed_now` 和 `cache_hit`。诊断函数与执行函数各自拥有会话缓存。

命名路径的逻辑表示是三元组，依次为路径变量、选择器和模式链。链中依次交替出现点与关系。点包含变量、标签、属性和空范围。关系包含描述和方向，描述中有变量、类型列表、属性及深度范围。无上界用 null 表示。`cypher_ast` 返回可阅读的 JSONB。内部 `_cypher_ir` 用文本编码区别元组和列表，以免改变原有绑定器的语义。这个内部表示暂不承诺跨版本兼容性。

## 代码边界

- `src/cypher/grammar` 与 `src/cypher/include` 基于 Apache AGE 提交 [2c8be68](https://github.com/apache/age/tree/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e/src/backend/parser) 和 V7 的原始变长路径修改。许可与声明在 `src/cypher/LICENSE` 和 `NOTICE`。变更涉及路径选择器、关系类型并集、路径推导、EXISTS、函数与表达式的原始表示、名称长度和最终分号处理。已移除语法阶段对 AGE 数据类型与 VLE 函数的依赖。生成代码由 Flex、Bison 输出。
- `src/cypher/frontend.c` 解析后核对只读子集、运算符、变量名和重复属性键。保留变量、方向、深度、关系类型、WHERE、投影、排序与聚合信息。写入和未支持的语法报错。原始查询限制为 64 KiB。
- `cypher/runtime.py` 仅在缓存未命中时调用 C 解析函数。`cypher/parser.py` 留作历史语义对照，不再打入服务端运行时。现阶段 C 解析后仍经 Python 绑定及 SPI 参数化 SQL，不包含通用原生 C 绑定器或完整 openCypher。
- 源码包预置生成的 C 文件。若修改语法，使用 Flex 2.6.4、Bison 3.8.2 与 m4 运行 `bash src/cypher/regenerate.sh`，保持 GLR 的冲突计数检查。Bison 会对继承的 name-prefix 写法给出弃用警告。

## 离线核对

解压后在压缩包根目录执行。需要 Python 3.11、Pandoc、sha256sum，开启 Python 断言。

```bash
sha256sum -c SHA256SUMS
cd pgadj-j/tests/j
python3 report.py build/report
diff ../../docs/J.md build/report/pgadj-J.md
```

## 独立前端与执行入口验收

在源码根目录运行。实测环境为 Linux x86-64、GCC 和 PostgreSQL 18.7，采用 Debian 的安装布局。设置带有 `lib/postgresql/18` 和 `share/postgresql/18` 的前缀，必要时另设 `PLPY_PREFIX`。使用普通系统用户，Python 需有 psycopg2，工作路径需足够短以容纳 Unix socket。使用测试脚本时在独立副本内操作，结果会写回 tests/j/results。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
bash tests/j/run.sh
```

脚本编译动态库，使用 Unix socket 创建临时集群。仅安装 pgadj 时逐条比较 33 个模板的诊断树和绑定器实际收到的元组，检查原有 28 条、补齐的 5 条及额外正反例。再安装 PL/Python 与配套扩展，在两点一边的图上验证实际调用次数。`parser_cost.py` 在独立后端临时函数中加载旧解析器，单独计量构造相同逻辑树的开销。旧解析器在本轮不会参与正式查询。另有 PGXS Makefile，本次实测通过 `tests/build.sh` 编译。

## 完整 SF1 热测

数据文件、版本和系统要求见 `tests/i/README.md`。需要约 5 GiB 可用磁盘，建库排序还需要 /dev/shm 的可用空间。正式计时沿用 I 的 165 组输入、调度种子和结果校验。新建副本运行测试，避免改动 I 的归档。以下命令从源码根目录执行，源数据目录为绝对路径。包中不包含完整数据集和数据库程序。

```bash
set -e
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
root=$PWD
run=$(mktemp -d /tmp/pgj-XXXXXX)
cp -a Makefile src sql include cypher pgadj*.control "$run/"
mkdir -p "$run/tests/i/results" "$run/tests/h" "$run/tests/ldbcprops"
cp tests/build.sh "$run/tests/"
cp tests/i/*.{py,json,sh,cpp} "$run/tests/i/"
cp tests/ldbcprops/env.sh "$run/tests/ldbcprops/"
cp -a tests/h/queries "$run/tests/h/"
cd "$run/tests/i"
python3 verify_input.py
bash run.sh init
for stage in index recent properties setup gate; do
  bash run.sh "$stage.py"
done
for stage in check plans bench; do
  bash run.sh check.py "$stage"
done
python3 "$root/tests/j/collect.py" "$PWD" --preflight
bash run.sh stop
python3 "$root/tests/j/collect.py" "$PWD"
cd "$root/tests/j"
python3 report.py build/report
```

若中断，在该副本的 tests/i 下运行 `bash run.sh stop`。停库会执行校验并保留临时数据供检查。建库临时表空间路径在 `build/tmpdir`。报告复原时会校验新旧摘要、参数化 SQL、输出列与逻辑算子，重算逐查询和逐输入结果。
