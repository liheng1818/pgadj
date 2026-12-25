# pgadj 与 Apache AGE 的 Cypher 接口

两者都允许应用通过 PostgreSQL 驱动执行 `SELECT * FROM …`，把 Cypher 原文与参数分开传递。迁移时可以保留这种调用方式。需要适配的地方是函数选择、参数绑定和结果解码。

## 0.9 默认接口

pgadj 0.9 把读写合并到 `pgadj.cypher(graph, query, params)`。与 AGE 一样，含 `RETURN` 的写入按列返回记录，无 `RETURN` 时返回零行。pgadj 使用 `text` 图名和查询文本、可选的 `jsonb` 参数对象及 PostgreSQL 原生结果类型。AGE 使用 `name`、`cstring` 和 `agtype`。两个扩展的类型、建图和权限模型仍有差异。需要五项写入计数时，继续调用 `pgadj.cypher_write`。

```sql
SELECT * FROM pgadj.cypher(
  'demo', $$MATCH (p:Person {id:$id})-[:KNOWS]->(f:Person) RETURN f.name$$,
  '{"id":101}'::jsonb
) AS t(name text);
```

[0.9 点、边、路径、参数与动态属性](0.9.md) · [0.9 验收用例](../tests/native09/run.sql)

## 0.8 兼容入口与 AGE 的实测对照

以下内容基于 pgadj 0.8-L5 的 C 核心和 [Apache AGE PG18 分支的 e43dc1a](https://github.com/apache/age/tree/e43dc1a12b78fba4acef9835b2b10379b8d243b4)。两组示例已在 PostgreSQL 18.7 的两个独立数据库中验证。AGE 的扩展版本为 1.8.0。示例仅比较接口和结果，不涉及性能或完整语言兼容性。

## 调用约定

| 项目 | pgadj | Apache AGE |
|---|---|---|
| 会话准备 | `LOAD 'pgadj'`，使用 `pgadj.` 限定名 | `LOAD 'age'`，通常把 `ag_catalog` 放入搜索路径 |
| 图准备 | 注册点边 Heap、图索引和属性映射 | `create_graph()` 后可以用 Cypher 创建数据 |
| 入口 | 读取用 `pgadj.cypher_native`，写入用 `pgadj.cypher_write` | 读写都用 `ag_catalog.cypher` |
| 图名与查询 | `text, text`，支持把查询文本作为数据绑定 | 常规调用为 `name, cstring`，查询使用美元引号常量 |
| 参数 | 通用读入口使用两组名称和值数组。写入口接受可选的 `jsonb` 对象，可直接传值或用 `$1` 绑定 | 第三个参数是可选的 `agtype`。使用时传 SQL 参数，例如预编译语句中的 `$1` |
| 读取结果 | `SETOF record`，按 `AS t(...)` 声明 PostgreSQL 列类型 | `SETOF record`，通常声明 `AS t(... agtype)` |
| 写入带 RETURN | 固定一行，含五个计数和一个 `result jsonb`，每个返回行对应一个子数组 | 按声明的列逐行返回，可返回完整节点、边和路径 |
| 写入无 RETURN | 仍返回一行计数和 `result = []` | 声明一个 `agtype` 列，返回零行 |
| 执行路径 | C 解析、绑定、优化和图执行，原生遍历使用 CustomScan。写入通过 PostgreSQL SPI 维护受管 Heap | AGE 在分析阶段将 Cypher 转换为 PostgreSQL 查询树，由 AGE 与 PostgreSQL 执行 |

pgadj 的读接口另有两参和三参重载，用于受限的单点和路径查询。**三参读入口的第三项是单个值**，不能当作 AGE 的通用参数映射。含写子句的查询即使以 `MATCH` 或 `UNWIND` 开头，也要使用 `cypher_write`。不要根据第一个关键词自动分流。

## 同一个图上的读写示例

图名为 `demo`，两个 Person 分别为 Alice（101）和 Bob（102），有一条从 Alice 指向 Bob 的 KNOWS 关系。下面的片段假定已经初始化图和会话。完整建图、执行、断言与回滚见文末的 SQL 文件。

### 读取 Alice 的朋友

pgadj 将 Cypher 参数 `$id` 对应到 bigint 参数数组。两个空数组用于文本参数。查询返回一行 PostgreSQL 的 `text` 值 `Bob`。

```sql
PREPARE friends(bigint) AS
SELECT * FROM pgadj.cypher_native(
  'demo', $$MATCH (p:Person {id:$id})-[:KNOWS]->(f:Person) RETURN f.name$$,
  ARRAY['id'], ARRAY[$1], '{}'::text[], '{}'::text[]
) AS t(name text);
EXECUTE friends(101);
```

AGE 将 SQL 的 `$1` 作为 `agtype` 参数映射。返回的 `agtype` 字符串在 psql 中显示为 `"Bob"`。

```sql
PREPARE friends(agtype) AS
SELECT * FROM cypher(
  'demo', $$MATCH (p:Person {id:$id})-[:KNOWS]->(f:Person) RETURN f.name$$, $1
) AS t(name agtype);
EXECUTE friends('{"id":101}');
```

### 更新 Bob 的姓名

pgadj 的写入口不要求调用方声明结果列。也可以把下面的第三个参数换成 SQL 参数 `$1`，预编译时声明 `jsonb`。

```sql
SELECT * FROM pgadj.cypher_write(
  'demo', $$MATCH (p:Person {id:$id}) SET p.name=$name RETURN p.name$$,
  '{"id":102,"name":"Chen"}'::jsonb
);
```

| vertices_created | edges_created | vertices_deleted | edges_deleted | properties_set | result |
|---:|---:|---:|---:|---:|---|
| 0 | 0 | 0 | 0 | 1 | `[["Chen"]]` |

`properties_set` 统计显式 SET 或 REMOVE 引发的属性写入行次。它与变更过的不同属性名数量可能不同。JSONB 只承载写参数和返回值，执行计划保留在 C 数据结构中。

AGE 使用同一个读写入口。返回一行，列名为 `name`，值为 `"Chen"`。在本次核对的 AGE 版本中，将 JSON 字面量直接转换为 `agtype` 并放在第三个位置会报 `third argument of cypher function must be a parameter`。

```sql
PREPARE rename_person(agtype) AS
SELECT * FROM cypher(
  'demo', $$MATCH (p:Person {id:$id}) SET p.name=$name RETURN p.name$$, $1
) AS t(name agtype);
EXECUTE rename_person('{"id":102,"name":"Chen"}');
```

### 多行写入与空结果

对两个 Person 执行 `MATCH (p:Person) SET p.name='A' RETURN p.id ORDER BY p.id`，pgadj 交付一行，`properties_set = 2`，`result = [[101],[102]]`。AGE 交付两行，分别为 `101` 和 `102`。如果去掉 RETURN，应用应从 pgadj 读取计数，不能用 SQL 返回行数判断实际改动了多少顶点。

## 构建与复核

原生扩展的 PGXS 构建只需 PostgreSQL 18 开发工具链和 C 编译器。启用 LLVM 的 PostgreSQL 安装还应提供匹配的 Clang 与 LLVM 工具。默认安装 `pgadj`，保留 PostgreSQL 扩展 SQL 和 PL/pgSQL 管理函数。不需要 Python、PL/Python 或 AGE。旧的 `PGADJ_CORE_ONLY` 开关已经移除。

在源码根目录执行。构建检查使用临时目录和 DESTDIR，阻断 Python 调用，并验证残留的旧 SQL 不会被安装。

```bash
bash tests/release/build.sh
make
make install
```

使用全新的空测试库和管理员连接。两个脚本使用独立事务，结束时回滚。第二项仅用于比较，要求另一个数据库具备 AGE 安装文件。

```bash
psql -X -d pgadj_test -f tests/release/pgadj.sql
psql -X -d age_test   -f tests/release/age.sql
```

- [pgadj 验收脚本](../tests/release/pgadj.sql)检查两条执行计划的 GraphExpandPipeline、参数化读写、事务内读回、保存点回滚、无 RETURN 和多行返回。
- [AGE 对照脚本](../tests/release/age.sql)在相同数据上验证相同的查询与返回行为。
- [pgadj 函数声明](../sql/pgadj--0.9.0.sql)、[读写分流](../src/access/program.c)、[写入返回值](../src/cypher/gx_write.inc)。
- [AGE 函数声明](https://github.com/apache/age/blob/e43dc1a12b78fba4acef9835b2b10379b8d243b4/sql/age_query.sql#L49-L54)、[参数检查与写入列约束](https://github.com/apache/age/blob/e43dc1a12b78fba4acef9835b2b10379b8d243b4/src/backend/parser/cypher_analyze.c#L510-L632)。

## 使用边界

pgadj 当前原生入口要求超级用户，写入要求可写的 READ COMMITTED 事务。属性需要预先映射。通用读入口目前应投影标量、数组或适配的复合列，不能直接照搬 AGE 的 `RETURN p` 返回完整节点。写入结果会汇总为一个 JSONB 值，批量写入宜只返回必要的字段。

旧版前端仅留在 Git 检出中供历史实验复现。PGXS 构建、安装、Git 源码归档和 L5 打包脚本均排除该前端。测试工具仍可使用 Python。安装不会自动卸载旧数据库里的 `pgadj_cypher`，也不会删除旧安装目录中其他扩展的文件。
