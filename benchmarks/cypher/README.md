# 用 Cypher 对比 pgadj 和 Neo4j

测试包含 LinkBench 的节点与边操作，以及 LDBC SNB Interactive v2 的社交网络混合负载。两端使用同一批输入。pgadj 通过 JDBC 调用 `pgadj.cypher()`，Neo4j 使用 Bolt。PostgreSQL 只作为 pgadj 的宿主。计时之外用批量导入、索引和一致性检查来准备图。

这是工程快测，不能作为 LDBC 官方审计分数。默认只运行 v2，绝不将 v1 的 CSV 交给 v2 驱动。旧的 v1 Release 保留。

## 直接下载 v2 数据

|规格|GitHub Release|上游原始内容|数据附件数|
|---|---|---|---:|
|SF1|[ldbc-snb-v2-sf1](https://github.com/liheng1818/pgadj/releases/tag/ldbc-snb-v2-sf1)|初始图及增删 CSV、Raw Parquet、因子表|3|
|SF10|[ldbc-snb-v2-sf10](https://github.com/liheng1818/pgadj/releases/tag/ldbc-snb-v2-sf10)|初始图及增删 CSV、Raw Parquet、因子表|13|
|SF100|[ldbc-snb-v2-sf100](https://github.com/liheng1818/pgadj/releases/tag/ldbc-snb-v2-sf100)|初始图及增删 CSV、因子表，上游未发布 Raw Parquet|68|

所有命令从仓库的 `benchmarks/cypher` 目录执行。下载只依赖 Python 3.10+、curl、GNU tar 和 zstd。按需选择一个规格。

```bash
python3 download_v2.py --sf 1   --data ./bench-work/data --extract
python3 download_v2.py --sf 10  --data ./bench-work/data --extract
python3 download_v2.py --sf 100 --data ./bench-work/data --extract
```

`--list` 查看文件、字节数和 SHA-256，`--verify-only` 复查已下载的压缩包。省略 `--extract` 只下载合并。网络中断后重复相同命令，从通过校验的分卷继续。单卷最多 320 MiB，逐卷写入同一个临时压缩包，不需要同时保存两份完整分卷。仓库的 `data/sf*.json` 固定了每个分卷和整包的哈希。已有的手动解压目录应通过 `bench.py --data ... --offline` 使用，下载器拒绝覆盖未经它标记的目录。

数据源是 [LDBC Datagen BI pre-audit](https://ldbcouncil.org/benchmarks/snb/datasets/#snb-business-intelligence)。[Interactive v2 的参考流程](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/blob/cf9eb70be5016f05da0d81944a1c8892c85ebfe5/scripts/generate-all.sh)也使用 Datagen 的 BI 模式。这里转成 Interactive v2 的参数和更新流，运行 Interactive 查询。发布包没有预置任何一方的数据库文件。

## 环境与安装

建议使用独占 Linux x86-64 实验机、普通系统用户、cgroup v2、JDK 21、Python 3.11、git、curl、GNU coreutils、util-linux、g++、zlib 开发包和 PostgreSQL 18。预先按[项目构建说明](../../README.md)编译并安装 pgadj，确保 `pg_config`、`postgres`、`initdb`、`pg_ctl` 和 `psql` 来自同一套 PG18。避免在多用户机器上运行，临时实例只监听回环地址，PG 使用 trust，Neo4j 关闭认证与 HTTP。

```bash
export PATH="$(pg_config --bindir):$PATH"
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
python build.py
python bench.py plan --suite both --nodes 100000 --sf 1 --singles
```

`build.py` 取得固定提交，检查 JAR 和 Neo4j Community 5.26.12 压缩包的 SHA-256，生成客户端与 C++ 转换器。可用 `--neo /path/to/neo4j-community-5.26.12` 指定干净的已解压发行版。编译需要网络并使用受信的上游源。通过 `--home /large/bench` 统一指定缓存和运行根目录，构建、运行与报告时保持一致。工作路径需为不含空格的常规路径。

## 运行

```bash
# 只测链路是否打通。SMOKE 的短窗口不评分。
python bench.py run --suite linkbench --nodes 10000 --concurrency 1 --smoke --run-id smoke-01

# 对齐首轮规模，依次测两个引擎，包含 10 个 LinkBench 单项
python bench.py run --suite both --nodes 100000 --concurrency 1,4,16 --singles \
  --sf 1 --threads 4 --operations 1800 --tcr 0.28 --cpus 0,1,2,3 --run-id baseline-01

# 仅生成输入，随后使用同样的参数导入、校验与运行
python bench.py prepare --suite ldbc --sf 10 --threads 4 --operations 1800 --tcr 0.28 --run-id sf10-01
python bench.py run     --suite ldbc --sf 10 --threads 4 --operations 1800 --tcr 0.28 --run-id sf10-01
python bench.py report  --suite ldbc --sf 10 --run-id sf10-01
```

未传 `--cpus` 时选可用的前四个逻辑 CPU，最后一个留给客户端，其余分配给数据库。两个数据库的计时负载串行执行，进程会同时驻留内存。默认 pgadj 先跑，LinkBench 每组交换顺序。下一轮用新 `--run-id` 与 `--first neo` 对调。端口默认 55432 / 17687，允许 `--pg-port` 和 `--bolt-port` 覆盖，端口占用时直接退出。新建的数据库位于运行目录，正常退出和捕获到终止信号时停止。启动过的目录拒绝重用，以免已写入的数据混入下一轮。异常中断后请先检查对应的进程和日志。

SF1 的 4 核、16 GiB 快测配置不保证能容纳更大规格。仅 SF100 发布压缩包就约 22.54 GB。需另计解压、Parquet、DuckDB 临时排序、导出文件、两套数据库、索引与 WAL。勿从压缩包大小推算实验机所需总空间。设置 `CONVERT_MEMORY`、`BENCH_HEAP`、`BENCH_PAGECACHE`、`BENCH_BUFFERS`、`BENCH_IMPORT_MEMORY` 改变转换和实例内存。C++ 转换器额外保留每个顶点的 64 位业务 ID。按实际导入顶点数预留 pgadj 容量。大图上还需要检验宿主、扩展的图规模上限和超时。

## SF100 的三种输入路径

1. **同源生成**。在空目录使用 Docker 调用上游 Datagen，分别生成同规格、同配置的 Parquet、因子与 CSV，保留所有输出。资源参数请按机器设置。SF1 和 SF10 也能走该流程。
2. **外部预生成**。若已有同源 v2 参数文件和更新流，在同一数据根目录放入 `prepared-sf100/parameters/interactive-*.parquet` 和 `prepared-sf100/streams/{inserts,deletes}/*.parquet`。短读预检还需 `interactive-personId.parquet` 和 `interactive-messageId.parquet`。脚本优先使用这个目录。确保与快照来自同一生成配置。
3. **CSV 探索模式**。显式加 `--csv-inputs` 可仅用 Release 的 CSV 和因子表。转换器投影 v2 上游生成器需要的字段，合并初始图和插入批次，按业务键连接显式删除，检查删除数，随后仍调用上游参数与更新流生成器。CSV 没有完整的快照前删除历史，好友关系的历史删除只有日粒度，路径筛选可能发生变化。短读预检直接从初始图取 ID，计时短读继续由驱动触发。此路径标记在 `settings.json`，仅用于探索，不能与原始 Parquet 路径混合排名。默认缺少原始数据会明确退出。

```bash
# 同源生成，输出目录独立于镜像下载目录
DATAGEN_MEMORY=32G DATAGEN_CORES=8 bash generate_v2.sh 100 /large/datagen
python bench.py run --suite ldbc --sf 100 --offline --data /large/datagen --run-id sf100-raw-01

# 仅用 Release，明确接受 CSV 探索模式
python bench.py run --suite ldbc --sf 100 --csv-inputs --run-id sf100-csv-01
```

直接提供原始输入时，目录结构与 Release 解压结果一致，替换下方的 N 为 1、10 或 100。

```text
bi-sfN-composite-merged-fk/graphs/csv/bi/composite-merged-fk/{initial_snapshot,inserts,deletes}
bi-sfN-raw/graphs/parquet/raw/composite-merged-fk/
factors-sfN/parquet/raw/composite-merged-fk/
```

## 工作负载及修改记录

固定版本为 [LinkBench ac67d54](https://github.com/facebookarchive/linkbench/tree/ac67d54bf291eb9546d5480ffa4b2c2ef9ff0740)、[SNB Interactive v2 驱动 30a73a2](https://github.com/ldbc/ldbc_snb_interactive_v2_driver/tree/30a73a28614b3da326c851d7833ced9b17f11987) 与 [Cypher 参考实现 cf9eb70](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/tree/cf9eb70be5016f05da0d81944a1c8892c85ebfe5)。完整提交号和编译时的两处源码替换见 [build.py](build.py)。

### LinkBench

- 使用上游数据生成器和 Facebook 配置，单加载器，加载种子 51712。节点规模由 `--nodes` 控制。生成的边数和实际请求数由分布决定。逻辑对象与边端点分开表示，允许端点超出已存在的对象范围。两个引擎共用相同的 TSV。
- 混合与单项使用上游请求生成逻辑，客户端种子为 7021 加上 113 乘工作线程编号。LinkBench 原实现的更新边调用 addLink，这里调用 updateLink，并继续用相同的 MERGE 写入以区分操作统计。单独删除节点使用无重复的键排列，用尽键后判定样本不足。删除边保留 LinkBench 对逻辑隐藏和物理删除的区分。
- 使用自定义 Cypher 适配器、计时和直方图。单请求从进入适配器开始，包含参数转换、网络、执行、完整消费和解码。使用不同驱动，得到的是客户端观察值。混合组和边写入单项在计时后通过日志恢复逻辑变更。未重建物理布局，新增端点、缓存与日志等状态可能保留。节点写单项安排在关联读之后。严格冷启动对比应使用独立新用例。
- 10 秒窗口，最近三窗每窗至少 100 次，吞吐变异系数不超过 5%，P95 极差不超过中位值的 15%，并检查每操作磁盘读是否仍明显下降。连续两次通过后采集，最早 40 秒，最长等 180 秒。采集至少 60 秒且 5,000 次，最多 180 秒。未达到稳态时保留 60 秒诊断，标为 UNSTABLE。独占机器上才适合使用按进程统计的磁盘读指标。
- 可选 `--diagnose` 另存固定键 ABBA 对照、Neo4j PROFILE、单独的 `RETURN 1` 及批量 32 个节点的结果。它不会替换任何基准查询，不计入主测试。固定键读检查用 `raw/cross.csv` 的 mismatches 字段。

### LDBC SNB Interactive v2

- 由上游参数生成器和更新流生成器写 Parquet。两端共用这批输入。默认 SF1 每批 34 天，SF10 和 SF100 每批 1 天，可设置 `--batch-days`。需要重复同一参数集时，将首次生成的参数目录、更新流目录与快照一起保存。上游包含抽样和无序聚合，同一规模重新生成不保证逐字节一致。
- 参考 Cypher 模板只移除注释和外围空白。两端通过相同的参考操作类绑定参数、解码结果，适配器改为每线程复用连接。两端停用依赖 GDS 的 IC14a、IC14b。其余 15 类复杂读、7 类短读、8 类插入、8 类删除启用。短测未必触发所有类别。驱动队列等待从 2 秒调整到 180 秒，防止慢启动时读不到写入流。没有将更新替换成占位语句。
- 采用上游按 SF 选择的调度文件。SF1、10、100 的 update_interleave 分别为 1619、162、17。TCR 是虚拟时间间隔换算为实际调度间隔的系数，越小请求越密。相同 TCR 在不同 SF 下并非相同请求率。0.28 用于复现快测，不承诺能满足更大图的调度。需校准时两端使用相同的新参数并重建干净实例。
- 先各取一组参数执行，显式回滚，检查 38 类操作的错误和结果。保留外层行顺序，比较前对列表内部排序。空结果和只验证执行成功的插入分别标记 EMPTY 和 EXEC。计时后按原始时间戳匹配写入，复查最终目标和同一键的后续覆盖。相同时间戳无法消歧的记录在日志中提示。检查不能证明所有级联副作用正确。
- 驱动 warmup 为 0，在线调度不跳过，事后按 20 秒窗口检查稳定性。连续两次通过三窗判断，采集期至少 120 秒、1,000 次操作。超过 5% 的操作晚于计划 1 秒以上，标记为 SCHEDULE_FAIL。报告中的 whole 覆盖整轮，selected 为筛选段。只有双端均 OK、结果校验通过且工作量可比时，才适合解释稳态性能。不同查询成本、派生短读、超时或错误会使简单比值产生误导。

## 输出与检查

在 `HOME/runs/RUN-ID/linkbench-nN/` 或 `HOME/runs/RUN-ID/ldbc-sfN/` 下查看 `settings.json` 与 `raw/`。优先检查 `raw/preflight.txt`、`raw/effects-final.csv`、`raw/stages.log`、`raw/system.csv`，再看 `raw/linkbench.csv`、`raw/snb-types.csv` 与 `raw/snb-{pg,neo}/summary.json`。前两项校验文件只针对 LDBC。LinkBench 有单独的 check 日志。命令异常退出时查看对应阶段日志，已开始的实例目录保留供诊断。

```bash
python -m unittest discover -s tests -v
```

测试覆盖下载清单、分卷续传与损坏拒绝、驱动选项、结果比较和跨引擎 CSV 映射。合成小图可以检验 ID 和关系映射，不能证明大规模导入、内存容量或性能。

### 并发写诊断

`python diagnostics/write_locks.py --out /tmp/pgadj-locks.json` 在独立 PG18 临时集群执行阻塞矩阵和物理写计数。它利用多个会话人为控制事务释放，不产生性能分数。`python diagnostics/workload.py /path/to/linkbench-n100000` 可复核 LinkBench 的写请求构成、预热与采样期间的去重边键和初始图命中数。
