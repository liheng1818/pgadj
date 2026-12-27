# 上游 mgbench 与 pgadj

基准使用 [Memgraph 的完整 tests/mgbench](https://github.com/memgraph/memgraph/tree/d7762c23bccc7445a37620373b706a6672580bf0/tests/mgbench)，版本由 [UPSTREAM](UPSTREAM) 固定。pgadj 仓库只维护 [传输适配](pgadj.hpp)、[上游接入补丁](pgadj.patch)、构建校验和双库正确性验收。上游源码和依赖按其[原许可证](https://github.com/memgraph/memgraph/blob/d7762c23bccc7445a37620373b706a6672580bf0/licenses/BSL.txt)使用。

两库运行同一个上游 `benchmark.py` 和同一份 C++ `client`。Python 在计时外选择负载、生成参数和收集报告。上游 C++ 客户端负责工作线程、连接生命周期、计时和延迟分位数。Neo4j 走原生 Bolt，pgadj 每个线程建立一个 libpq 连接，调用 `pgadj.cypher`。协议编码、返回值解码和数据库执行成本仍会有差异。

当前固定版本能发现 16 套负载、168 个查询模板。pgadj 选用上游 Neo4j 分支的 Cypher，保留原查询和参数。实际可测范围取决于两库共同支持的语法、数据模型和返回类型。未提供自定义 GraphCRUD、等价 SQL 替代或失败后换驱动的路径。

## 构建

使用一份独立的 [Memgraph 源码 ZIP](https://github.com/memgraph/memgraph/archive/d7762c23bccc7445a37620373b706a6672580bf0.zip) 解压目录或对应提交的完整工作树。需要上游编译环境、CMake、Conan 2、Python 3.10+、GNU patch、sha256sum 和 libpq 开发文件。ZIP 不包含预编译依赖，离线机器需预先准备上游工具链和依赖缓存。

从 pgadj 仓库根目录执行，按实际位置设置路径。脚本会在指定的 Memgraph 源码目录原地应用补丁。初次核对 53 份上游文件，重复执行时也会核对原始内容，任何负载文件变化都会使校验失败。

```bash
ADAPTER="$PWD/benchmarks/cypher/mgbench"
MG=/path/to/memgraph
bash "$ADAPTER/build.sh" "$MG" --prepare-only
cd "$MG"
bash ./build.sh --build-type Release \
  -DPGADJ_INCLUDE_DIR=/path/to/directory-containing-libpq-fe.h \
  -DPGADJ_LIBPQ="$GAUSSHOME/lib/libpq.so" \
  --target memgraph__mgbench__client
CLIENT="$MG/build/tests/mgbench/client"
ldd "$CLIENT" | grep libpq
```

openGauss 7.0.0 使用对应的客户端库和运行时依赖。PostgreSQL 18 可使用系统 libpq 开发包，省略两项 `-D`。如果已有配置完成的 CMake 构建目录，也可运行 `bash "$ADAPTER/build.sh" "$MG" "$MG/build"`。两库整个对比过程使用同一个二进制文件。

## 数据和只读验收

使用独立测试库，预先加载相同的上游数据集并创建语义相同的索引。适配模式 `preloaded=1` 跳过建库、清库、索引初始化和导入。上游原有的非适配运行方式仍可用于其支持的数据库。写负载会修改已加载的数据，重跑前恢复两库各自的初始快照。

以下示例要求两库已有 Pokec Small 的 10,000 个 User 和 121,716 条有向关系。原版 `expansion_1` 查询按 User.id 找到顶点，返回所有出邻居的 id。openGauss 使用 [P4 安装与属性说明](../../../ports/opengauss/p0/P4-properties.md)，需要在点表建 bigint 属性 id 和对应 UBTree 索引，保留 User 标签。只有 V.kid 的旧 GraphCRUD 库不能直接使用。PostgreSQL 18 需要在每个连接启用 pgadj 规划器钩子，可设置 `PGOPTIONS='-c session_preload_libraries=pgadj'`。

```bash
export PGHOST=127.0.0.1 PGPORT=16000 PGDATABASE=pokec PGUSER=your_user
export PGADJ_GRAPH=lb PGADJ_TYPES=bigint
python3 "$ADAPTER/validate_pair.py" "$MG" "$CLIENT" --port 17742
```

需要登录时，在环境中设置 `PGPASSWORD`、`NEO4J_USERNAME` 和 `NEO4J_PASSWORD`。命令中的 `--no-authorization` 关闭上游额外的细粒度权限测试，不关闭数据库认证。只读验收覆盖 14 个模板，每项使用 4 个样本逐条调用同一个客户端的 `--validation`，核对输入摘要和返回值。抽样不能代替全图校验。

## 用同一份客户端运行

在 71 的 192 个物理核上，数据库固定使用 0–95，客户端固定使用 96–191。其他机器按可用核数调整。下列例子为单项定时运行，改 `W=1` 可测单并发。两个命令串行执行，失败后停止。

```bash
set -e
cd "$MG/tests/mgbench"
W=96
common=(pokec/small/arango/expansion_1 --installation-type external
        --client-binary "$CLIENT" --client-language cpp --no-authorization
        --warm-up cold --num-workers-for-benchmark "$W" --time-depended-execution 60)
taskset -c 96-191 python3 benchmark.py "${common[@]}" --vendor-name pgadj \
  --export-results "pgadj-$W.json" --vendor-specific preloaded=1 query-count=10000
taskset -c 96-191 python3 benchmark.py "${common[@]}" --vendor-name neo4j --databases neo4j \
  --export-results "neo4j-$W.json" --vendor-specific preloaded=1 query-count=10000 bolt-port=17742
```

- `--vendor-specific` 放最后。`query-count` 在 isolated 模式固定输入条数，跳过会实际执行查询的校准步骤。省略它时使用上游校准与缓存。默认 cold 仅跳过显式预热，不清空系统缓存。
- `--time-depended-execution` 沿用上游拼写，定时模式会循环使用输入。报告的 `count` 是输入条数，`queries_executed` 是实际执行量。核对两端 `input_sha256` 一致，再看 `raw_throughput`、`latency_stats`（秒）、`retries` 和实际时长。结果里的外部进程资源占用可能为空，需要单独采集。
- 对需要唯一键的新增和删除，去掉定时参数，按有效键数做单次定量执行。定时回放可能重复创建或删除已经不存在的记录。固定输入摘要一致也无法保证两库执行顺序和完成数量相同。
- `pgadj.cypher` 返回 record。用 `PGADJ_TYPES` 指明一批查询统一的返回列，如 `bigint,bigint`，无 RETURN 时保留一个 bigint 占位列。返回模式不同的查询分开执行。复合类型按文本读取，跨库验证优先使用标量。两边 preloaded 模式均只尝试一次，执行失败时终止，避免重复提交。
- 补丁同时修正上游定时模式多线程启动时间和输入循环下标的竞争。完整上游工作负载、其他厂商入口和报告工具仍在原目录。旧版本测试结果只供历史参考。

## Pokec Small 原生 68 项验收

在空库执行 install.sql，使用默认映射 lb。导入脚本按每 200 个独立命令提交一个事务，写入经过原生 Cypher 入口。下载上游的
[pokec_small_import.cypher](https://s3.eu-west-1.amazonaws.com/deps.memgraph.io/dataset/pokec/benchmark/pokec_small_import.cypher)。用原文件导入空 Neo4j 库并建立 User.id 索引。
在 pgadj 侧执行下面的命令。导入器校验文件摘要，在导入阶段把 User.id
同时用作 kid。属性 id 只有普通 UBTree 索引，允许不同节点使用重复值。

```bash
python3 "$ADAPTER/pokec_load.py" pokec_small_import.cypher > pokec.sql
gsql -v ON_ERROR_STOP=1 -f pokec.sql
python3 "$ADAPTER/pokec_cases.py" "$MG" > cases.jsonl
python3 "$ADAPTER/validate_pair.py" "$MG" "$CLIENT" --port 17742
```

pokec_cases.py 仅选择上游路径，直接调用 get_queries。每个读模板取四组参数，
写模板取一组。validate_pair.py 默认只读，追加 --include-writes 会在两库提交写入，
只适用于可丢弃的独立副本。写入验收要求 gsql 和 cypher-shell 在 PATH 中，
连接到与客户端相同的库。脚本先检查初始状态，完成读模板后再执行 11 个写模板。
在独立的只读核对步骤中，检查点边数、变更的标签、属性、端点和类型，并用
pgadj_p0.neighbors 在两个方向核对新增边的 EdgeRef。核对查询不进入基准负载。
完整运行后应有 10,106 个点、121,720 条边。失败或中断后先恢复两库初始快照。

```bash
python3 "$ADAPTER/validate_pair.py" "$MG" "$CLIENT" --port 17742 --include-writes
```

| 阶段 | 上游路径数量 | 核对内容 |
| --- | ---: | --- |
| P0-0 | 9 | 单跳邻居、年龄过滤、更新属性和新增边 |
| P0-1 | 8 | 节点对象、WITH 传递、按属性查点和单跳 LIMIT |
| P0-2 | 8 | 匿名节点、匿名端点、关系对象、多标签属性和 UNWIND |
| P1-1 定长 | 26 | 2 至 5 跳、端点过滤、闭环关系对象和混合方向 |
| P1-1 变长 | 17 | 1 至 2、3、4、5 跳，按终点去重，过滤及完整节点投影 |

完整清单见 [pokec_cases.py](pokec_cases.py)。68 个上游路径中，部分路径共用查询形式。
需要单独计时时，按 cases.jsonl 的 types 为每个模板设置 PGADJ_TYPES。

P0-1 通过 JSONB 返回节点对象。labels 只含业务标签，properties 排除 SQL NULL、
kid、labels 和 x1ref。key 是单独的图内定位键。测试使用 --fixture 指定原始
pokec_small_import.cypher（默认为当前目录），按多重集比对，LIMIT 1 在合法
邻居集合内分别验证。结构化输出仅由验收脚本启用，不改变计时工作线程。

P1-1 默认执行 57 个只读模板，共 228 组参数。加上 11 个写入模板为 239 组。
返回两列的用例使用 `bigint,jsonb`，闭环三列使用 `jsonb,jsonb,jsonb`。
校验模式保留各列的原始类型。无序 LIMIT 分别检验两边返回的节点能否通过合法路径抵达。
长模式中最后一跳方向反转，同一条边不得来回使用。

如需观察宿主执行计划，请先按 [P1-1 说明](../../../ports/opengauss/p0/P1-1.md)
安装计划版并执行 graph_plan.sql。运行客户端前设置 `export PGADJ_GRAPH_PLAN=1`，
使每个 pgadj 会话在第一次规划前显式注册钩子。默认构建和 PostgreSQL 版本不设置此变量。
重新应用补丁时使用原始、未打补丁的上游目录。构建校验会拒绝旧版补丁和混合版本。

### 本地 68 项验证记录

[逐项结果与参数摘要](../../../ports/opengauss/p0/results/pokec-small-p1-1.json)
记录了原生模板、每组行数、实测计划和验证范围。两库分别在同一初始图之上先读后写。
本地使用上游工作负载和 get_queries 生成输入，分别交给真实的 openGauss 单用户后端
和 Neo4j Bolt 服务。完整的 C++ 客户端与正常服务模式还需在具备相应环境的机器上联测。

### 历史 P0 验证记录

[逐项结果与输入摘要](../../../ports/opengauss/p0/results/pokec-small-p0.json) 记录了
25 个上游模板的 67 次抽样。使用 openGauss Lite 7.0.0 的单用户后端和 Neo4j
Community 5.26.12 的官方 Python 驱动验证引擎语义。两库都核对了完整 User 属性
和 Friend 有向端点多重集。openGauss 另用逐笔提交复测每次写入并重启回读。
本机不允许创建 openGauss 服务所需的 Unix socket，单用户测试用本地辅助函数
分配 UNDO 区。完整上游 C++ 客户端未在此环境完成双库联测。该记录不含性能结论。

额外回滚检查有一个未解决的问题。单用户模式在同一后端执行
`pokec/small/create/edge`，回滚后立即以相同参数重试，更新 XD 时触发 Ustore
`Repeatedly set transaction information in tdSlot`。改动前后用同一份数据副本均可复现。
需在独立的正常服务实例确认。此项不在 25 个上游模板的正常提交验收内。
