# pgadj 0.8-J5 原生单点查询

## 仅构建核心

在包含 PostgreSQL 18 开发包的主机上，从源码根目录执行以下命令，指定与数据库版本相同的 pg_config。该构建不生成旧版的 PL/Python 扩展。PGXS 单独编译与暂存安装已在 PostgreSQL 18.7 验证，产物为 pgadj.so、pgadj.control 与 pgadj--0.8.0.sql。

```bash
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no install
```

## 运行

使用全新 PostgreSQL 18 试验库，安装号仍为 0.8.0。J5 的查询入口、模型读取、绑定和查询树构造均在 pgadj 的 C 模块中完成。可单独使用核心扩展。建图和管理沿用 0.8 已有的冻结图工具。以下例子不需要 Apache AGE、PL/Python 或配套扩展。

```sql
CREATE EXTENSION pgadj;
LOAD 'pgadj';

CREATE TABLE people(
    vid bigint PRIMARY KEY, label_id integer NOT NULL,
    id bigint NOT NULL, fn text, ln text, UNIQUE(id,label_id)
);
CREATE TABLE links(
    eid bigint PRIMARY KEY, src bigint NOT NULL, dst bigint NOT NULL,
    type_id integer NOT NULL
);
INSERT INTO people VALUES
    (1,7,101,'Lei','Li'),(2,7,105,'Lin','Chen');
INSERT INTO links VALUES (1,1,2,1);
SELECT pgadj.create_graph_index('social','people','links','C32');

INSERT INTO pgadj.vertex_model
    (graph_name,label,label_ids,key_name,properties,columns_)
VALUES
    ('social','Person',ARRAY[7],'id',
       ARRAY['id','firstName','lastName'],ARRAY['id','fn','ln']);

PREPARE lookup(bigint) AS
SELECT * FROM pgadj.cypher_native('social', $$
    MATCH (p:Person {id:$id})
    RETURN p.firstName AS given, p.lastName AS family
$$, $1) AS t(given text, family text);

EXECUTE lookup(101);
EXECUTE lookup(105);
EXPLAIN (COSTS OFF) EXECUTE lookup(105);
```

每个新连接应先执行 `LOAD 'pgadj'`，也可由管理员设置会话预加载以便 PostgreSQL 在外层查询解析前注册钩子。对于很小的表，顺序扫描是正常的成本选择。业务 ID 与 VID 属于不同的键，业务 ID 查询优先利用已有的顶点属性索引。该入口没有使用邻接页。

## 实现和边界

- C 入口位于 `src/cypher/point.c`。参考 Apache AGE [cypher_analyze.c](https://github.com/apache/age/blob/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e/src/backend/parser/cypher_analyze.c#L383) 的后分析钩子以及函数范围表项转换。复用已有 AGE 派生语法树和实体作用域函数。许可见 `src/cypher/LICENSE` 与 `NOTICE`。
- C 前端将函数范围表项改为子查询，直接创建 PostgreSQL Query、Var、Const、Param、OpExpr、CoalesceExpr 等节点。PostgreSQL 负责类型化投影、权限、执行计划、缓冲及 MVCC。入口没有 SPI 查询、JSON 计划或生成的 SQL 字符串。输入、输出均使用 PostgreSQL 类型。诊断、建库和外部测试脚本允许使用 JSON。
- 目前支持单个带标签的顶点、一个注册键的等值谓词、附加等值条件、属性投影、同类型属性的 coalesce。支持 integer、bigint、boolean 和 text。图名和 Cypher 文本是常量。一个命名的 Cypher 参数绑定第三个 SQL 实参，允许重复引用同一名字。常量查询可省略第三个实参。FROM 的列声明必须和输出顺序、类型、排序规则一致。
- 注册表按标签映射属性和实际列，支持一个标签映射多个物理 label_id。键是选路和查询范围的约束，不会额外施加唯一性或 LIMIT。跨标签重名 ID 的所有结果都应保留。需要唯一性时由堆表唯一约束提供。
- 新入口使用独立的关系型模型配置，不读取 J4 的 JSONB 绑定记录。映射替换使用 DELETE 加 INSERT。冻结图重建将级联删除旧模型。已生成的计划通过 STABLE 单次过滤器检查模型标识，失效时需重新注册模型、释放旧计划并再次 PREPARE。不要手动复用模型标识。仍使用管理员权限和冻结图。
- J5 为受限读子集。未实现关系模式、写入、聚合或完整 Cypher。超出范围直接报错，绝不隐式转到 J4。J4 的可选扩展继续用于旧查询与对照。后续用通用 Expand 组合表达路径，TwoHop 仅作为语义满足且成本有优势时的可选物理优化。

## 复验

离线检查需要 Python 3.11 以上和 Pandoc。解压后从包根目录执行。

```bash
sha256sum -c SHA256SUMS
cd pgadj-j5/tests/j5
python3 report.py build/report
diff ../../docs/J5.md build/report/pgadj-J5.md
```

在线测试使用全新源码副本、普通 Linux 用户、短路径、GCC、PostgreSQL 18 服务端开发文件、Debian 安装布局、taskset、psycopg2 和 zstd。核心独立验收无需 PL/Python。J4 对照需要额外的 PL/Python3u，可用 PLPY_PREFIX 指定路径。测试客户端由 Python 驱动，测试实例通过本地 Unix socket 访问，不监听网络。完整复验需要 CPU 0、1，约 2 GiB 可用磁盘和仓库 `tests/i/manifest.json` 指定的八份顶点输入及 Person_knows_Person.csv.zst，数据和数据库二进制未包含在压缩包中。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=$PG18_PREFIX/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
bash tests/j5/run.sh native
bash tests/j5/run.sh sf1
```

测试先运行无 PL/Python 的独立实例，再做三次独立建库、建索引和性能对照。每次都在引入 J4 前验证原始 IS4 的第一组答案。脚本自动停库、校验并删除新建的私有实例。复验将覆盖 results，建议保留原始副本。旧版 H、J 及 J4 的回归摘要留在 results/recheck-*.log。

原始记录中的 times 依次存放用例、输入序号或轮换 ID、执行排列序号、J4 纳秒、J5 纳秒和 SQL 纳秒。每轮逐项断言三条路径的完整结果，原始 IS4 再按既有规范核对 Neo4j 归档答案。保存热测明细、静态输入的结果摘要与计划，未保存整份顶点数据。
