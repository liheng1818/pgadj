# pgadj 0.8-L4 · Cypher 写入与增量维护

开发基线为 0f03764。仅在 PostgreSQL 18、8 KiB 页、隔离的管理员实验库中使用。扩展安装版本仍为 0.8.0，本轮新增内部表和函数，必须新建测试库。测试结果见 [L4 报告](../../docs/L4.md)。本包保留 L3 的原始查询与归属声明。

## 使用

先注册图的 Heap、顶点映射、关系映射和预留 VID 范围。本文例子使用 [fixture.py](fixture.py) 和 [mapping.sql](mapping.sql) 中的小图。写接口必须放在 FROM 中。会话先执行 LOAD，提交模式为 READ COMMITTED。顶点和边的真值在 Heap，三个 Store 沿用 NODE、Relationship XD 和 Dense。

```sql
LOAD 'pgadj';
SELECT * FROM pgadj.cypher_write(
  'sfadj',
  $$MATCH (p:Person {id:$id}) SET p.firstName=$name RETURN p.firstName$$,
  '{"id":101,"name":"Alice"}'::jsonb
);
SELECT * FROM pgadj.cypher_write(
  'sfadj',
  $$MATCH (p:Person {id:$a}), (q:Person {id:$b})
    CREATE (p)-[e:KNOWS {creationDate:$ts}]->(q)
    RETURN e.creationDate$$,
  '{"a":101,"b":102,"ts":1600000000000}'::jsonb
);
```

接口输出一行，依次为新增点、边、删除点、边、属性写入行次及 RETURN 的标量结果数组。properties_set 统计显式 SET/REMOVE 经 Heap DML 修改的行次，创建属性和重复赋值的计数口径与 Neo4j 不完全相同。JSONB 仅用作调用参数和返回容器。查询原文只进入 C 前端，图计划不序列化为 JSON，不调用 Python。底层通过 SPI 执行受管、参数化的 PostgreSQL DML，保留触发器、普通索引、MVCC 和 WAL。客户端仍需 SQL 包装，不提供 Bolt 端口。

## L4-A 到 L4-H 的交付与验收对应

| 阶段 | 当前范围 | 新增验收 |
|---|---|---|
| A | AGE 衍生语法树，绑定写作用域和映射，单次执行的易变 CustomScan | writes.py 检查未知变量、未知标签及 EXPLAIN ANALYZE |
| B | CREATE 点、带类型的有向边，OID 绑定的复合行批插。按端点选择逻辑关系的物理类型 | 参数化建边、新建点立即读取、错误端点拒绝 |
| C | SET 与 REMOVE 点边属性，按列和值归并相邻目标，更新后刷新读视图 | 中文、NULL、平行边属性、万点 UNWIND |
| D | DELETE 与 DETACH DELETE，按实体 ID 一次删除，保留匹配行计数 | 非孤点拒删、平行边和级联删除 |
| E | WITH、UNWIND、列表及父标签约束，写前物化当前输入 | 原文 U1–U8，含 Post:Message、Comment:Message 和回复评论 |
| F | OPTIONAL MATCH、变长路径、子图级联 | 原文 D1–D8，D1 涉及重复匹配，校验 RETURN count(*) |
| G | 同语句读己之写、错误回滚、受限 MERGE 分支 | 跨 WITH 唯一约束失败、点与已绑定端点的边各验证创建和命中 |
| H | SF1 双库原文回放、执行计划和存储层对照 | 逐步核对 260 次事务，保留原始耗时、查询哈希、受影响对象数、返回值 |

可执行范围由上述验收限定。尚未实现完整 openCypher 写语义。MERGE 支持单输入行的一个具名点或一个具名关系。多标签创建要求一个具体物理标签与一个已注册的父标签。属性写入仅覆盖映射列，关系模型支持单个 bigint 载荷。姓名等变长值仍由 Heap 承载。列表沿用 SF1 分号分隔映射，不能无损表达的元素被拒绝。INSERT 需要预留 VID。分配器从当前最大值及按代保存的高水位继续。跨代重建需重新检查容量。未开放任意 SQL 直接修改这些受管 Heap。

## 写入协议

1. 大批量点更新用连续的 CoverChange 数组接收 Index AM 回调。原序单调时直接按页分组，否则排序。仅非空、从下标 1 开始且已验证连续递增的 bigint 数组可以转为范围，缺口、倒序、重复和含 NULL 的数组继续使用 ANY。非 HOT 情况继续写 TID 历史。
2. 小事务先取得共享图锁。单点 SET、最多 32 个 EID 的修改或删除、单页会话临时表的插边可以并发。Heap 行锁先行，发布前按 VID 排序取得事务级端点锁，等待后用新快照读取路由。分配连续物理块时，边写入串行执行发布部分，提交前释放分配锁。大批次、点增删、级联及多数 Cypher 结构写入仍取得排他图锁。单点 Cypher 属性更新使用 FOR UPDATE 并在等待后重新检查匹配。跨语句相反加锁次序仍可能触发 PostgreSQL 死锁检测，调用方应整笔重试。
3. 仅使用方向、邻居 VID 和 EID 匹配旧邻接，TID 不作为逻辑身份。Dense 直接叶、目录下的独立叶、同一叶内多条改动均可局部复制。单边更新二分定位，密集批次按单向游标推进。双向共享页一次归并两个有序方向，包含自环的两个邻接项。树的路径复制沿用 L3。批次跨叶、跨类型、降级、下溢或超出当前分裂容量时保留端点重建。
4. 路由变更和被替换叶页的退役记录在同一事务提交。后续替换从同一代的队列中锁定最早候选，调用 PostgreSQL GlobalVisTestIsRemovableFullXid 判断旧路由的删除事务能否回收。安全后用共享缓冲区与 Generic WAL 全页镜像复用，不原地改写可见叶页。回滚会撤销退役登记及领取。可复用的是已退役的单向和双向 Dense 叶页。旧分支、目录、XD、TID 日志、回退重建和中止遗留的新物理页仍需要压实。文件不会自动缩小。当前仅验证单机主库，未提供热备回放冲突保护、复制或 PITR 认证。

## 复现

使用独立工作副本。运行会重写 results 下的同名文件。依赖 PG18 开发头文件、可复制的无 pgadj 安装前缀、Bison 已生成文件、C/C++ 编译器、Python 3、psycopg2、neo4j Python 驱动、zstd、pandoc、taskset。数据目录须符合 ../i/manifest.json。仅在隔离的本地数据库运行，Neo4j 的实验脚本关闭认证。

```bash
# 从仓库根目录开始，先按本地环境设置 PG18_PREFIX、PG18_INCLUDE、SF1_DIR 和 NEO4J_HOME
bash tests/build.sh normal
cd tests/l4
for test in writes parallel local reclaim; do bash small.sh "$test"; done
bash sf1.sh
# 如有留存的 L3 二进制，可在同一实例运行独立交替实验，脚本按 versions.json 校验二进制
# L3_SO=/absolute/path/to/pgadj-L3.so bash cross.sh
bash build/cluster.sh stop
```

在单独的空副本执行 Neo4j 导入。先在 neo 下将 model.py、neo_check.py、neo_map.cpp、neo_prep.py、run.sh 从 ../../l3/neo/ 链接进来，并将 input 链接至 SF1_DIR。运行 bash neo/run.sh，然后用独立前台会话 bash neo/run.sh start，等待数据库就绪。在 tests/l4 下执行 (cd neo && taskset -c 0,1 python3 neo_check.py)，再执行 taskset -c 0,1 python3 bench_write.py neo 10，最后 bash neo/run.sh stop。执行 python3 report.py build/reports 可从归档的结果重新生成 HTML、Markdown 和三份 CSV。原始 driver 保留于 ../k，旧查询在 ../l3/queries。测试使用原文和确定性新增对象，不启动 LDBC 更新流，不计标准分数。
