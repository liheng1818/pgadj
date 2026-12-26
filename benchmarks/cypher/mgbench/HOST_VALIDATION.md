# 远端执行任务 R1 · 图 CRUD 基线

本轮只比较 pgadj 与 Neo4j 的八个基础操作。在指定的 128 核、1 TiB、NVMe 隔离测试机执行。完成后回传结果并等待下一轮任务。先保存基线，后续每轮只改一个因素。

## 目标与边界

| 操作 | 点 | 边 |
|---|---|---|
| 新增 | NC 新业务键 | EC 已有点之间新增一条有向边 |
| 查询 | NR 业务键命中 | ER 端点与类型命中 |
| 更新 | NU 修改一个属性 | EU 修改一条已有边的属性 |
| 删除 | ND 删除孤立点 | ED 删除已有边 |

使用固定版本 mgbench 的 Python 客户端和 pgadj 项目的 graphcrud 负载。初始图为 10 万点、100 万边，分布 uniform，种子 2026。该规模名属于合成图。读写使用不同的源点集合。首轮不含 MERGE、热点、混合、复杂遍历、全文或向量。删除孤立点的结果不能推算级联删除成本。

## 准备

在干净检出目录中核实交给你的提交号。保留主机信息和所有原始产物。使用普通用户、隔离的 PG18 安装、JDK 21、Neo4j Community 5.26.12 和 Python 3.10–3.13。使用本机专用环境，两个临时实例仅监听回环且关闭认证。不要操作已有服务或数据，不改系统内核、存储策略或持久化语义。以下命令从 pgadj 仓库根目录运行。替换三个本机路径，工作目录应在 NVMe 上。

```bash
set -euo pipefail
export PG_BIN=/opt/pgsql18/bin
export NEO_DIST=/opt/neo4j-community-5.26.12
export BENCH_ROOT=/mnt/nvme/pgadj-tests
mkdir -p "$BENCH_ROOT"
WORK=$(mktemp -d "$BENCH_ROOT/r1.XXXXXXXX")
D="$PWD/benchmarks/cypher/mgbench"
R="$D/run.sh"
export MGBENCH="$WORK/mgbench"
export TMPDIR="$WORK"
{
  git rev-parse HEAD
  git status --short
  uname -a
  lscpu
  lscpu -e=CPU,CORE,SOCKET,NODE
  nproc
  grep Cpus_allowed_list /proc/self/status
  for f in /sys/fs/cgroup/{cpu.max,memory.max,cpuset.cpus.effective}; do
    if test -r "$f"; then echo "$f"; cat "$f"; fi
  done
  free -h
  df -h "$WORK"
  lsblk -d -o NAME,MODEL,SIZE,ROTA
  ulimit -n
  "$PG_BIN/pg_config" --version
  java -version
  python3 --version
} > "$WORK/host.txt" 2>&1
cat "$WORK/host.txt"
make -j8 PG_CONFIG="$PG_BIN/pg_config"
make install PG_CONFIG="$PG_BIN/pg_config"
python3 -m venv "$WORK/venv"
source "$WORK/venv/bin/activate"
python3 -m pip install -r "$D/requirements.txt"
bash "$D/build.sh" --fetch "$MGBENCH"
```

如果已有对应版本的 Memgraph 源码，可以用 tests/mgbench 的绝对路径替换 --fetch。构建脚本校验上游文件摘要。安装权限不足时使用普通用户拥有的专用 PG18 实例。

## 唯一要执行的性能任务

先根据拓扑划分 CPU。两库轮流使用同一组服务端 CPU，压测客户端独占另一组。按约 3 比 1 分配物理核，尽量均衡 NUMA，同一物理核的 SMT 线程分给同一组。以下编号仅适用于 0–127 都可用、每核一个硬件线程且布局合适的机器。若 CPU 配额明显小于可见核心数，先回报实际限制。

```bash
export DB_CPUS=0-95 CLIENT_CPUS=96-127
export PG_MAX_CONNECTIONS=160
export PG_SHARED_MB=8192 NEO_PAGECACHE_MB=8192 NEO_HEAP_MB=8192
args=(crud --size small --threads 1,4,16 --distribution uniform --seed 2026 --warmup 200 --count 2000)
printf '%s\n' "DB_CPUS=$DB_CPUS CLIENT_CPUS=$CLIENT_CPUS" \
  "PG_MAX_CONNECTIONS=$PG_MAX_CONNECTIONS PG_SHARED_MB=$PG_SHARED_MB" \
  "NEO_PAGECACHE_MB=$NEO_PAGECACHE_MB NEO_HEAP_MB=$NEO_HEAP_MB" \
  "run.sh $WORK/result ${args[*]}" >> "$WORK/host.txt"
bash "$R" --plan-only "${args[@]}" > "$WORK/preflight.json"
bash "$R" "$WORK/result" "${args[@]}"
cat "$WORK/result/verified.json"
cat "$WORK/result/comparison.csv"
```

资源设置作为本轮约定。两库的共享缓冲区和页缓存大小相同，仍需分别记录 PostgreSQL 后端内存、操作系统缓存和 Neo4j 堆。不要把缓存等大称为两库总内存相同。若有 sysstat，另行采集带时间戳的 mpstat、pidstat 和 iostat 每秒采样，分开记录服务端与客户端，结束时仅停止本轮启动的采样进程。

## 验收和回传

- 每库、每操作、每档并发执行两轮，交换先后顺序。每轮每库预热 200 次，计时 2,000 次，总计 96 个单库窗口、192,000 次计时操作。核查 verified.json 的 status 为 PASS、comparison.csv 有 24 行数据、windows.csv 有 96 行数据、配对输入摘要相同。核对两库全图和 pgadj 双向邻接校验。失败即停，保留日志与失败参数。
- 每行给出操作、并发、两库 TPS、P50/P95/P99 毫秒、重试、pgadj TPS 除以 Neo4j TPS 和相对各自单线程的扩展倍数。吞吐按两轮总请求除以总时长，分位数为两轮对应分位数的均值。报告单轮秒数。单轮不足 10 秒、同库两轮 TPS 最大值比最小值高出 15% 以上，或客户端先饱和，标记待复测。该阈值用于筛选，首轮只用于定位。
- 回传 host.txt、preflight.json、result 下的 plan.json、environment.json、builds.sha256、verified.json、comparison.csv、windows.csv、comparison.html、raw 和相关日志。汇报最值得复测的三项及证据，写明导入和验证耗时。保留数据库目录在本机，无需上传。不要提交代码或上传到公共仓库。

## 等待下一轮指令

协调方会先排除输入差异、客户端瓶颈和短窗口波动，再按结果下发一个模块。读侧可拆 NR/ER，再看出边计数和邻接 Top 20。写侧按 NC/EC、NU/EU、ND/ED 分开，之后再考虑同源写与混合竞争。扩展到 32、64、96、128 并发或更大图时，一次只变化一个维度。增删操作需要足够的互异键，先做计划预检。调优时保留原始基线、单独分支和可逆差异，按相同输入、相同并发重测两库，并复查其余基础操作是否退化。未经下一轮指令不自行扩测。
