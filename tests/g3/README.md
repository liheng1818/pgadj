# pgadj 0.8-G3 · SF1 热测复现

## 离线核对

在项目根目录运行 `OPENBLAS_NUM_THREADS=1 python3 tests/verify_g3.py`。需要 Python 3 和 NumPy，保留断言。该脚本对照文件校验和与独立工作量，检查图结果、属性和、每轮 VM 与 Heap 计数、数据库页面校验、主键扫描、重放的负例、原始计时与各个 CSV。性能门槛依据实测值判定，复核通过说明重算结果一致。

## 实例与数据

在普通 Linux 用户的专用实验环境中运行。需要 CPU 0 和 1、PostgreSQL 18 的 Debian 目录结构及服务器头文件、pg_visibility、pg_checksums、编译器、binutils、zstd、Python 3、NumPy、psycopg2、neo4j Python 驱动、JDK 21 和 Neo4j Community 2026.11.0。端口 5981 和 7764 限回环地址，采用实验认证。新鲜导入请预留至少 1 GiB 空间。脚本使用临时数据库，重跑请使用源代码包的独立副本，避免覆盖归档的结果。

```bash
export LAB_ROOT=/absolute/path/to/lab
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
export NEO4J_HOME=/absolute/path/to/neo4j
cd tests/g1
source ./env.sh
python3 prep.py
bash java.sh
taskset -c 0,1 bash import.sh 0 1
export G1_BUILD="$PWD/build"
cd ../g3
bash prepare.sh
bash replay.sh 0 1
bash run.sh 0 1
bash regress.sh
OPENBLAS_NUM_THREADS=1 python3 analyze.py
python3 report.py
```

LAB_ROOT/v 如存在，须可用上述 Python 依赖。生成 HTML 还需 pandoc。这里的数据格式与 [G1](../g1/README.md) 相同，九个原始 SF1 源文件的 SHA-256 见 ../g1/ref/graph1.json。可用已有且已停止的两个 Block 数据目录替代导入，G1_BUILD 指向包含 neo0、neo1、walk.jar 的上级目录。replay.sh 会复制数据与配置，检查路径后启动私有实例，完成后停止进程并删除测试副本。正式计时不包含构建、拷贝、导入和预热。SF1 文件、数据库环境和可执行库没有打包。

## 对照设计

- 先运行两个 Block 实例，各测一张图。随后 PostgreSQL 按图串行运行。G2 与 G3 分别绑定不同的格式标签，配对比较使用同一实例、两个数据库和两个后端。每个输入的执行顺序交替，其他条件保持一致。
- 在 G2 配对完成后释放对应的实验数据库，再在 G3 后端构建同样内容的第二对紧凑 Heap。G1 读取器和 G3 紧凑读取器共享这份紧凑布局。三个读取器均使用同一后端，测试库通过 -Bsymbolic 隔离内部 C 符号。两种对照均在源表启用全可见后验证属性和与结果摘要。
- PG 探针使用与普通入口相同的游标、VM、队列和去重逻辑。T 不读取属性，V 读取点创建时间，N 统计名字的字符数，E 对去重前的每个邻接项累加边时间戳，VE 同时读取点边时间。SQL 列另行调用常规 BFS，聚合计数、终点与距离和。独立的 g2filter.py 使用无探针构建验证真实筛选。测试用 codec.c、诊断接口都不在扩展安装 SQL 内。
- 每轮 25 个输入，随机顺序和固定种子。paired 的 5 个模式和 SQL 各运行一次。control 的 T 和 SQL 在每轮轮换三次，先对同轮三次取中位数，再对 16 个主测轮次取中位数。E 在 control 每轮一次。G1–G5 分别取 5 个输入的均值，ALL 是 25 个输入中位数之和。区间为相邻两个轮次成块的 4,000 次百分位重采样，同一组 PG 读取器配对，Block 独立重采样。
- 阶段 A 的键值分区和阶段 B 的紧凑键原始数据在 results/phaseA 与 results/phaseB。B 使用两个后端作控制对照。C 的最终控制组统一到同一后端，仍保留 B 原始数据。B/C 差异不能完全归因于某一个函数。软件包内 one.tar.gz、two.tar.gz 分别是 G1 读取代码和 G2 版本，phaseB.tar.gz 保存实验中间版。Git 基线依次为 629a8c5、b6c0f5e、edf4bc1。压缩包不含 Git 仓库。重新采样不应沿用旧结果的校验清单。
