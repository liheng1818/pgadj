# openGauss 7.0.0 上的 P4 原生属性

在专用 PG 兼容模式空库按 [README](README.md) 编译并安装，执行 `gsql -X -v ON_ERROR_STOP=1 -d "$PGDATABASE" -f install_edgeref.sql`。这会创建图 lb。当前版本增加了标签数组、关系类型字典并允许 name 为空。已有 P3 或 P4-4 库没有这些定义，升级时要新建库并重新加载。测试不需要修改 openGauss 内核。

## 建模与索引

属性名就是 Ustore 原生列名。使用 SQL DDL 管理列、默认值、约束和 UBTree。没有独立的属性映射、属性副表、VID、EID 或 E1。每个库一张图，共用一张点表和一张边表。关系类型对应 16 位类型号。指定边类型的写入在首次使用时注册类型，后续只查字典。点的业务键 kid 和边的两个端点不可通过 SET 修改。

```sql
ALTER TABLE pgadj_p0.person ADD COLUMN age integer;
ALTER TABLE pgadj_p0.person ADD COLUMN email text;
ALTER TABLE pgadj_p0.edge ADD COLUMN weight numeric(10,2);
CREATE UNIQUE INDEX person_email ON pgadj_p0.person USING ubtree(email);
CREATE INDEX person_age ON pgadj_p0.person USING ubtree(age);
CREATE INDEX edge_weight ON pgadj_p0.edge USING ubtree(weight);
```

示例使用已有的 name 列。大写属性名在 SQL DDL 中要用双引号保留大小写。Cypher 不会自动扩表。热路径仍可通过 X1 和邻接直接读取业务键或度数。属性查询从 pg_attribute 绑定当前列类型，列标识符由数据库引用，属性值、标签和类型用 SPI 参数传递。索引是否入选取决于 SQL 优化器。写入和删除一律走 Cypher，禁止在已有图上直接修改基础表行或重写表。

```sql
SELECT * FROM pgadj.cypher('lb',
  $$CREATE (a:Person:Engineer {kid:1,name:$n,email:$e,age:32}) RETURN a.name,a.age$$,
  '{"n":"Alice","e":"a@example.org"}') AS t(n text,age integer);
SELECT * FROM pgadj.cypher('lb',
  $$CREATE (b:Person {kid:2,name:'Bob',email:'b@example.org',age:29}) RETURN b.kid$$)
  AS t(id bigint);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH (a:Engineer {email:$s}),(b:Person {email:$t})
    CREATE (a)-[r:KNOWS {weight:2.75}]->(b) RETURN type(r),r.weight$$,
  '{"s":"a@example.org","t":"b@example.org"}') AS t(kind text,w numeric);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH (a:Person:Engineer {kid:1}) SET a:Reviewer RETURN labels(a)$$)
  AS t(labels text[]);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH (a:Person {kid:1})-[r:KNOWS]->(b:Person {kid:2})
    SET r.weight=$w RETURN r.weight$$,'{"w":3.25}') AS t(w numeric);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH (a:Reviewer {kid:1})-[r:KNOWS|LIKES]->(b:Person)
    WHERE r.weight>=2 RETURN b.name,r.weight AS w ORDER BY w DESC LIMIT 20$$)
  AS t(n text,w numeric);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH ()-[r:KNOWS]->() WHERE r.weight>3 RETURN count(r)$$) AS t(n bigint);
SELECT * FROM pgadj.cypher('lb',
  $$MATCH (n:Person {kid:1}) REMOVE n:Reviewer RETURN labels(n)$$) AS t(l text[]);
```

## 范围和语义

- 基础标签 V 对图中所有顶点成立，不能移除。附加标签在点表的 labels 数组中维护。多标签模式要求全部匹配。命名点的一个模式或一次标签操作最多 16 个标签。单条标签 SET 或 REMOVE 可改变多个标签，和属性修改分语句执行。labels(n) 返回 text[]，type(r) 返回 text。
- 每条边只有一种类型。查询可省略类型或用竖线列出最多 16 种，写入只接受一种。指定源点 kid 的遍历从 X1 进入，只有读取或过滤边属性才需要通过 EdgeRef 回边表。没有源点 kid 时，允许从属性索引进入。沿用 [EdgeRef](P4-4.md) 的生命周期锁、端点对锁、分片保护和搬迁修复。
- 支持原生标量和参数，已测 bigint、integer、boolean、numeric、text、varchar、date、jsonb 和一维 integer[]。数组通过 JSON 参数传入。返回记录的列类型必须和原生列匹配，最多 12 列。REMOVE 属性写入 SQL NULL，非空约束由数据库检查。
- 仍是单跳 Cypher 子集。支持属性图模式、AND 比较、IS NULL、IS NOT NULL、排序、LIMIT、CREATE、SET、MERGE 关系、DELETE 和 DETACH DELETE。新建点需要 kid。更新和删除点、写边的每个端点需要 kid 或匹配单个点的属性条件。多匹配端点报错，平行边按条件逐条处理。不会在缺少端点时隐式创建点。事务写入要求 READ COMMITTED。
- 新增类型只在第一次分配时串行化，类型号从预置的 R（7）向上递增，不回收。物理列 x1ref、src、dst、rel_type、labels 和 eid 保留，禁止作为属性读写。没有通用的 Cypher DDL 或多跳执行器。

## 验证

在独立空库安装 EdgeRef 后运行 `python3 tests/p4_properties.py`。用另一组空库运行双库短测。提前按 README 构建 MGBENCH，配置 openGauss 的连接环境，Neo4j 使用独立空实例、回环地址和无认证 Bolt。两端的测试数据都会保留。不要在仍需保留现有数据的实例上运行。

```bash
export PG_MAX_CONNECTIONS=128
export NEO_PORT=17839
python3 tests/graphcrud_pair.py --vertices 4000 --edges 32000 \
  --distribution uniform --threads 1,32,96 --warmup 96 --count 288
```

程序输出到当前目录下的新 paired-og-* 目录。数据初始化不计时。GraphCRUD 的原始 12 项、hot 和 mix 均通过 mgbench 固定请求客户端执行。逐请求验证返回值，逐窗口检查两端请求摘要，并独立核对最终点、边、属性和 pgadj 全部双向邻接。标准测试只用 V、R、kid、ts，新增的通用属性与多标签另由专项回归验证。
