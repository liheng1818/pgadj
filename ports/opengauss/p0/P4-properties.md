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

示例使用已有的 name 列。大写属性名在 SQL DDL 中要用双引号保留大小写。Cypher 不会自动扩表。热路径仍可通过 X1 和邻接直接读取业务键或度数。[P1-3](P1-3.md) 直接从关系描述符和类型目录绑定属性。读取按条件选择 UBTree 或 Ustore 扫描。更新与删除使用原生执行器接口。写入和删除一律走 Cypher，禁止在已有图上直接修改基础表行或重写表。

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
- 以下说明单跳写入和基本查询。支持属性图模式、AND 比较、IS NULL、IS NOT NULL、排序、LIMIT、CREATE、SET、MERGE 关系、DELETE 和 DETACH DELETE。新建点可以省略 kid。更新和删除点、写边的每个端点需要 kid 或匹配单个点的属性条件。多匹配端点报错，平行边按条件逐条处理。MATCH 未命中时不会隐式创建端点。事务写入要求 READ COMMITTED。
- 新增类型只在第一次分配时串行化，默认类型 R 保留编号 7，其他类型从 8 向上递增，不回收。物理列 x1ref、src、dst、rel_type 和 labels 保留，禁止作为属性读写。属性 DDL 由客户端执行。多跳读取见 [P1-1](P1-1.md)。

## Pokec 模式的扩展

- 新建点省略 kid 时，用当前事务号和命令号生成负数候选值。持有与显式 kid 相同的生命周期锁后检查冲突，最多尝试 64 次，主键约束最终把关。该值只需在当前存活的点之间唯一。用户属性 id 仍是普通列，不会被用作隐式主键。X1Ref、EdgeRef 和磁盘格式不变。
- 支持单个匿名点、两个空匿名端点之间的一条有向边，以及原样传递一个或两个绑定变量的 WITH，可跟 WHERE。UNWIND 只实现两个常量整数边界、步长为 1 的闭区间，单次最多 1,000 行，后接不引用迭代变量、不指定 kid 且无 RETURN 的匿名点 CREATE。整条语句在调用方事务内执行。
- 用 jsonb 接收 RETURN n 或 RETURN e。节点包含 kind、key、labels 和 properties，隐式基础标签 V 不进入业务标签数组。关系包含 kind、type、start、end 和 properties，start 与 end 按实际方向给出端点 kid。不返回存储地址，平行边保留结果条数。对象是结果投影，没有引入独立属性存储。

## 验证

在独立空库安装 EdgeRef 后运行 `python3 tests/p4_properties.py`。双库性能测试使用[上游 mgbench](../../../benchmarks/cypher/mgbench/README.md)。
