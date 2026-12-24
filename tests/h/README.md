# pgadj 0.8-H · 只读 Cypher 原型

从源码根目录执行命令。扩展面向隔离实验库，要求 PostgreSQL 18、8 KiB 页面、管理员和主库非 SERIALIZABLE 快照。以冻结的 pgadj 图为基础，点边完整数据仍在 PostgreSQL Heap。图索引持有期间源表 DML 受限。默认不安装语言扩展。

## 安装与使用

在配有 PostgreSQL 18 服务端开发工具和匹配的 PL/Python 3 的机器上，可使用 PGXS 的 `make PG_CONFIG=/path/to/pg_config` 和 `make install PG_CONFIG=/path/to/pg_config`。Makefile 会调用 Python 3 生成配套扩展 SQL。本次实际验证采用 tests/h/cluster.sh 私有安装流程。旧的 0.8.0 实验动态库不包含 pgadj_shortest_distance，需要使用本包编译的版本。在全新的隔离数据库执行以下示例。

```sql
CREATE EXTENSION pgadj;
CREATE EXTENSION plpython3u;
CREATE EXTENSION pgadj_cypher;
SET pgadj.dense_layout = 'direct';
SET pgadj.enable_vm = on;
CREATE TABLE people(vid bigint PRIMARY KEY, label_id int NOT NULL,
                    id bigint, firstname text, lastname text, created bigint);
CREATE TABLE links(eid bigint PRIMARY KEY, src bigint NOT NULL, dst bigint NOT NULL,
                   type_id int NOT NULL, since bigint);
INSERT INTO people VALUES (1,7,101,'Lei','Li',1),(2,7,105,'Lin','Chen',2);
INSERT INTO links VALUES (1,1,2,17,2025);
VACUUM (ANALYZE) people;
VACUUM (ANALYZE) links;

SELECT pgadj.create_graph_index('demo','people','links','C32',17,
       'since','created',ARRAY['id','firstname','lastname']);
SELECT pgadj.bind_cypher('demo','{
  "labels":{"Person":7},
  "properties":{"id":"id","firstName":"firstname","lastName":"lastname"},
  "relationships":{"KNOWS":[{"id":17,"property":"since"}]}
}'::jsonb);
SELECT * FROM pgadj.cypher('demo',$cy$
  MATCH (p:Person {id:$id})-[e:KNOWS]-(f)
  RETURN f.firstName AS name, e.since AS since
$cy$,'{"id":101}');
SELECT * FROM pgadj.cypher_rows('demo',$cy$
  MATCH (p:Person {id:$id})-[e:KNOWS]-(f)
  RETURN f.firstName AS name, e.since AS since
$cy$,'{"id":101}') AS r(name text,since bigint);
SELECT pgadj.cypher_plan('demo',$cy$
  MATCH (p:Person {id:$id})-[e:KNOWS]-(f)
  RETURN f.firstName AS name, e.since AS since
$cy$,'{"id":101}',true);
```

两种返回形式都应给出 Lin 和 2025。`cypher_plan` 的最后一个参数默认为 false，传 true 会真实执行查询并返回单独的 EXPLAIN ANALYZE 结果。诊断接口的 cache_hit 表示本会话同一诊断函数是否复用编译结果。重建图会清除绑定，之后需要再次执行 `bind_cypher`。

## 代码与安全边界

- `cypher/parser.py` 沿用 0.7 的有限语法并加上重复属性和方向校验。`bind.py` 校验动态映射，在登记时扫描全部源表，收集各标签属性不同值数量、关系行数及端点标签组合。属性指定物理列名，分隔文本可使用二元素数组，边属性沿用单个已绑定 bigint 列。名称区分大小写。
- `planner.py` 和 `batch.py` 按语法树生成参数化 SQL 与算子列表，不按查询编号选路。PostgreSQL 执行聚合、连接和排序。已有 G7 候选路径钩子参与成本比较。SQL 中的图计算显式使用 pgadj 原生函数。
- `runtime.py` 在服务端用 SPI 准备查询，按图、代次、绑定修订号、文本和参数类型缓存，每个会话每个入口最多 128 个计划。一次提取 128 行。图算子内部仍有物化，提取批次不代表端到端流式执行。构建脚本只嵌入本包代码。PL/Python 为不受信任语言，保持管理员隔离，未授权给 PUBLIC。
- `src/storage/scan.c` 新增原生双向最短距离。按较小前沿逐层搜索，反向遵循边的方向，复用原生游标、VM、HOT 与边可见性检查。队列受 work_mem 限制。只输出长度，未返回完整路径。正长度 shortestPath 只对不同端点查找，OPTIONAL 在无解时保留空值。普通 MATCH 无路径时不返回行。
- 仅支持实验覆盖的只读子集。定长匹配保留平行边与同一次 MATCH 内 EID 排重。变长 BFS 仅支持排除起点、从 1 跳开始、有上限且随后 WITH DISTINCT 终点的语义。支持整数列表参数 UNWIND、标量投影、部分聚合、可选匹配、排序、分页等。不支持通用路径枚举、任意值类型、写入或完整 openCypher。未实现顶层 MATCH 语法和 Bolt。

## 复验

压缩包根目录运行 `sha256sum -c SHA256SUMS`。进入 pgadj-h 后，离线重算无需数据库。

```bash
(cd tests/h && python3 -B verify.py)
```

如需重跑，复制一份干净工作树。使用非 root Linux 用户、CPU 0 和 1、PostgreSQL 18.7、C 编译器、Python 3、psycopg2、zstd。PG18_PREFIX 指向含 lib/postgresql/18 和 share/postgresql/18 的私有 usr 树。PLPY_PREFIX 同理，已有 plpython3 时可省略。脚本使用私有 UNIX 套接字和临时测试库，关闭 TCP，不操作已有数据库。SF1 原始 CSV 和系统软件未打包，初始验收无需 SF1。

```bash
export PG18_PREFIX=/absolute/path/to/pg18/usr
export PG18_INCLUDE="$PG18_PREFIX/include/postgresql/18/server"
export PLPY_PREFIX=/absolute/path/to/plpython/usr
bash tests/h/run.sh smoke
export SF1_DIR=/absolute/path/to/sf1/input
# input 内为匹配摘要的 csv.zst，同级有 validation.gz
(cd tests/ldbcprops && source env.sh && python3 prep.py)
bash tests/h/run.sh bench
(cd tests/h && python3 -B verify.py)
```

`tests/h/results/initial.json` 为首版，`batched.json` 为批量展开阶段，`typed-pilot.json` 为类型列试跑，`hot.json` 为最后一轮。样本依次记录查询、从 0 开始的参数序号、返回方式、纳秒数和答案摘要。`plans.json` 为计时外的每组输入计划，`unbound.json` 是 17 项未通过绑定或规划的首个错误。查询来自既有 0.7 测试包，LDBC 许可和声明保存在 queries 目录中。IC1、IS2、IS7 的历史适配和原文均保留。当前执行的 IC1 修正了两处 NULL 判断。
