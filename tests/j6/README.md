# pgadj 0.8-J6 · PostgreSQL 18 原生 GraphExpand

本包在 J5 提交 929ddf0 上继续开发。补丁 J6-engine.patch 仅含引擎与构建改动，完整源码、基准驱动和结果位于 pgadj-j6/。实验版本号沿用 0.8.0，请在全新 PostgreSQL 18 测试库安装。已有同号扩展不会自动获得新增的目录表和内部函数。

## 核心构建

在源码根目录指定 PostgreSQL 18 的 pg_config。核心构建不依赖 Apache AGE、PL/Python、pgadj_cypher 或服务器端 JSON 转换。

~~~bash
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no
make PG_CONFIG=/path/to/pg_config PGADJ_CORE_ONLY=1 with_llvm=no install
~~~

## 最小示例

管理员在新库中执行。每个新连接先加载 pgadj，以便在 PostgreSQL 解析 SQL 时注册钩子。两个 heap 存放点和边。建图采用已有的冻结图管理接口，遍历路径使用 C。以下八跳上界的查询返回 3。

~~~sql
CREATE EXTENSION pgadj;
LOAD 'pgadj';
SET pgadj.enable_vm=on;

CREATE TABLE people(
    vid bigint PRIMARY KEY, label_id integer NOT NULL, id bigint NOT NULL,
    fn text, ln text, UNIQUE(id,label_id)
);
CREATE TABLE links(
    eid bigint PRIMARY KEY, src bigint NOT NULL, dst bigint NOT NULL,
    type_id integer NOT NULL
);
INSERT INTO people VALUES
  (1,7,101,'甲','陈'),(2,7,102,'乙','张'),
  (3,7,103,'丙','王'),(4,7,104,'丁','李');
INSERT INTO links VALUES (1,1,2,17),(2,2,3,17),(3,3,4,17),(4,3,1,17);
VACUUM (FREEZE, ANALYZE) people;
VACUUM (FREEZE, ANALYZE) links;

SELECT pgadj.create_graph_index('social','people','links','C32');
INSERT INTO pgadj.vertex_model(graph_name,label,label_ids,key_name,properties,columns_)
VALUES ('social','Person',ARRAY[7],'id',
        ARRAY['id','firstName','lastName'],ARRAY['id','fn','ln']);
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label)
VALUES ('social','KNOWS',17,'Person','Person');

PREPARE reach(bigint) AS
SELECT * FROM pgadj.cypher_native('social',$$
  MATCH (u:Person {id:$u})-[:KNOWS*1..8]->(x)
  WHERE x<>u WITH DISTINCT x RETURN count(*)
$$,$1) AS t(n bigint);
EXECUTE reach(101);
EXPLAIN (ANALYZE, TIMING OFF, COSTS OFF) EXECUTE reach(101);

SELECT * FROM pgadj.cypher_native('social',$$
  MATCH p=(u:Person {id:101})-[:KNOWS*2..3]->(x)
  RETURN x.firstName AS name, length(p) AS hops
$$) AS t(name text, hops bigint);
~~~

## 实现与限制

- src/cypher/expand.inc 解析一个带键等值条件的起点、方向、边模型、标签和结果列。Cypher 文本必须是常量，可传一个类型明确的标量。输出由 AS 子句描述。边模型登记源和目标的逻辑标签，边类型号由 type_id 指定。显式终点标签按物理标签号检查，省略时使用登记的端点模型解析属性。跨不同模型的无向遍历应显式指定终点标签。
- src/access/expand.c 用参数化 CustomPath 替换内部标记。规划器以关系行数和平均度数估算，BFS 每层可按实际宽度调整访问顺序。这里使用全图均值，尚未引入逐边类型直方图。CustomScan 支持重扫和提前结束，执行计划带有 Store 路由、紧凑键、属性和回表计数。
- src/storage/expand.inc 复用冻结图读取器。以 VID 访问 NODE，再按需要读取 XD 或 Dense。按路径保存游标，禁止重复使用同一 EID。一般路径可能随深度呈指数增长。仅有语义证明时改用分层去重。位图和队列受 work_mem 限制，超过限制返回错误。点属性按整行覆盖判断，缺列或 VM 不能证明可见时通过 NODE 中的 TID 读取 heap。大整数转义和 NULL 边属性同样回退。拓扑可达性依赖建图时的端点校验与冻结保护。
- 支持固定 1–64 跳链和单段有界变长，三种方向，终点属性、最后一条定长边的已登记 bigint 属性、路径长度、计数和受限排序。SQL 起点扫描可使用现有属性索引。普通查询不会路由到另一个脚本执行引擎。未实现完整 openCypher。仅支持管理员在主库非 SERIALIZABLE 快照下读取静态冻结图。

## 复现

使用未安装 pgadj 的可复制 PostgreSQL 18 测试前缀，设置 PG18_PREFIX、PG18_INCLUDE、PATH 和动态库路径。客户端需要 Python 3、psycopg2，报告生成需要 pandoc。测试驱动在数据库外运行。下列脚本使用短路径工作目录和独立实例，请从源码副本运行。

~~~bash
bash tests/build.sh normal
bash tests/j6/cluster.sh native
(cd tests/j6 && python3 report.py build/report)
~~~

SF1 对比依赖 tests/i/manifest.json 对应的 31 个 .csv.zst 文件，另需 PostgreSQL 18 的 plpython3u 供旧版对照使用。数据文件和数据库实例不附带。请按 tests/i/README.md 配置 SF1_DIR 与 LAB_ROOT，保证可用 CPU 0、1 和独立测试目录。若需保持本包的原始证据，另复制源码后再建库，执行以下命令。

~~~bash
cd tests/i
bash run.sh verify_input.py
bash run.sh init
for step in index recent properties setup gate; do bash run.sh "$step.py"; done
bash run.sh ../j6/bench.py
bash run.sh ../j6/bench.py --repeat
bash run.sh ../j6/depth.py
bash run.sh stop
cp build/j6-* results/checksums.txt results/storage.json results/gate.json ../j6/results/
cd ../j6
python3 report.py build/report
~~~

主测和复测分别记录在 j6-hot.json 与 j6-repeat.json。initial.json 是批读和唯一性优化前的诊断快照。报告同时核验 J4 归档、Neo4j Block 主测与独立复测、45 个物理计划和全部答案摘要。归档的旧样本不能被新实例运行覆盖。报告使用的 J4 PostgreSQL 设置必须匹配，换版本测试时另行归档。
