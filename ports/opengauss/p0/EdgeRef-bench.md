# EdgeRef 搬迁与并发短测

用同一份 [GraphCRUD EU](../../../benchmarks/cypher/crud/cases.tsv) 评估旧版 P4-0 和新版 P4-4。每次只将一条边的 ts 更新一次，走参数化 pgadj.cypher，核对返回值。脚本独立运行，不需要构建 mgbench。

```cypher
MATCH (a:V {kid:$s})-[r:R]->(b:V {kid:$t}) SET r.ts=$v RETURN r.ts
```

## 运行

1. 准备两个源码目录，旧版用 [P4-0 ZIP](https://github.com/liheng1818/pgadj/archive/7517078ad894408974529ef3089b8fe844c419a4.zip)，新版用含本文件的 ZIP。OLD 和 NEW 均指向各自的 ports/opengauss/p0 绝对目录。将新版的 tests/edgeref_bench.py 单独复制到旧版 tests 下。各自保留原来的编解码器、安装 SQL 和测试库。
2. 按 [README](README.md) 准备 openGauss 7.0.0、PG18 服务端头文件和 Python 3.9+。每版都在配套目录执行 make clean、make -j 和 make install。使用专用测试实例，切换动态库前停库，安装后启动。两种 EdgeRef 编码不兼容，每版单独创建一个 DBCOMPATIBILITY 'PG' 的新空库。留出至少 97 个可用连接，固定资源、持久化和数据库参数。不要在其他实例共用的安装目录中替换库文件。
3. 设置 GAUSSHOME、PGHOST、PGPORT、PGUSER、PGDATABASE 和所需的认证环境。各自在对应目录执行下面的命令。将 BUILD 设为 p40 或 p44，OUT 指向各自未占用的 JSONL 绝对路径。

```bash
set -e
gsql -X -v ON_ERROR_STOP=1 -d "$PGDATABASE" -f install_edgeref.sql
timeout -k 5s 165s python3 tests/edgeref_bench.py --expect "$BUILD" --out "$OUT" \
  --clients 1,32,96 --ratios 0,1,10,50,100 --vertices 128 \
  --single-count 300 --count 2400 --warmup 100 --sample-ms 200 \
  --window-seconds 20 --budget 150
```

两个文件均以 PASS 结束后离线对比。OLD_JSON 和 NEW_JSON 指向上述两个文件。

```bash
python3 "$NEW/tests/edgeref_bench.py" --compare "$OLD_JSON" "$NEW_JSON" > paired.csv
```

## 数据与时间

- 初始化只接受空图。单事务构造 128 点、6,400 条有向边，每点 50 入、50 出。通过当前版本的 edge_ref、type_entries 和 build_directory 批量构造双端 Dense 邻接，提交前独立解码全图。测试会给该专用库的边表添加 payload 列并保留数据，不清空任何表。
- 每个顶点一半的边有 6,144 字节的原生 text 值，一半为 NULL。两类都只更新 ts。比例表示计时请求中选择带大字段边的百分比。逐条核对每次更新前后 ctid 是否改变，跨页数单独报告。若实际搬迁集合与预期有差异就中止。大字段是用来诱发搬迁的实验条件，测试也包含两种行形态的处理成本。
- 每个并发档只创建一批常驻进程，每进程一个连接。每个窗口总计预热 100 次。每个客户端都完成预热后按同一单调时钟起跑。每个窗口内的端点对互异，不同客户端可以共享顶点。预热、建连、全量校验均不计入 TPS。每个版本只装载一次，相同顺序复用图，不同窗口间物理布局会演变。
- --count 是全窗口总请求数。单并发默认取它与 300 的较小值，可用 --single-count 覆盖。比例为 0 至 100 的整数，数量须能精确实现目标比例。每类最多有 25 × 顶点数条边，预热也占用这个额度。--seed 控制选边。--sample-ms 默认 0，启用时按间隔采样数据库等待，wait_counts 是各次采样中活跃连接数的累加。
- 15 个窗口各跑一次。每个窗口达到计数即结束，20 秒为计时上限，单版 150 秒预算包含造数与校验。外层 timeout 限制连接、在途 SQL 和退出清理时间。任何失败、超时或验证不通过均停止，已完成的窗口逐行保留。排查后换新库和输出文件，不拼接残缺结果。
- 每个窗口后核对全表端点、ts、大字段、两端邻接、Dense 路由及孤块。比较时检查参数、窗口顺序、每客户端请求摘要与实际搬迁数。TPS 以共同起点到最后请求完成的墙钟时间计算。延迟为客户端单次调用时间，含提交。WAL 是实例插入位置之差，含后台活动。speedup 是新 TPS 除以旧 TPS。留意 start_skew_ms 和样本量，短测只用于定位趋势，避免从一次小样本判断稳定 P99。

离线单元测试可执行 `python3 tests/test_edgeref_bench.py`。

## 本地验证记录

openGauss Lite 7.0.0，fsync 和 synchronous_commit 均为 on。上面这组参数下，[旧版](results/p44/eu-p40.jsonl) 用时 100.796 秒，[新版](results/p44/eu-p44.jsonl) 用时 59.712 秒。各 15 个窗口、25,500 次计时更新、8,211 次实际搬迁，逐条返回值、目标搬迁集合和每轮双向全图校验通过，无错误或重试。该环境只用作正确性验证，客户端起跑最大延迟约 352 毫秒。32 并发、50% 搬迁的新版 TPS 在这次短测中低于旧版，建议在性能机上关注该组。

```bash
python3 tests/edgeref_bench.py --compare results/p44/eu-p40.jsonl results/p44/eu-p44.jsonl
```
