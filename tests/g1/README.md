# pgadj 0.8-G1 属性读取热测

本目录包含冻结的 F3 图格式上的两组 SF1 诊断。测试代码仅供隔离实例使用，不安装公开 SQL 接口，不改变三个 Store 的文件格式。原始结果文件在 results，正式轮次与预热分开保存。

## 离线验收

在项目根目录运行以下命令。需要 Python 3 和 NumPy。测试会校验原始记录的 SHA-256、重算所有 CSV，并注入八种计数或属性和的错误，验证检查器会拒绝它们。

```bash
OPENBLAS_NUM_THREADS=1 python3 tests/verify_g1.py
```

## 在隔离环境重跑

请使用新副本。脚本在本机回环口 7764 和 5981 上使用实验认证，Neo4j 允许测试过程访问底层游标，PG 创建临时的独立安装副本，结束后会删除自己的临时数据目录。不要在共享服务上运行。建议至少留出 600 MiB 空间。使用 Linux 上的 CPU 0、1，需具备对应亲和性。准备 PG 18.7 的 Debian 布局、pg_visibility 和相应头文件、Neo4j Community 2026.11.0、OpenJDK 21、cc、zstd、Python 3、psycopg2、neo4j 驱动以及分析用 NumPy。将 SF1 的竖线分隔、首行为表头的 zstd 文件放在同一目录，文件名为 ref/graph1.json 中的表名加 .csv.zst。输入文件的摘要必须匹配。

```bash
cd tests/g1
export LAB_ROOT=/absolute/path/to/lab
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export NEO4J_HOME=/absolute/path/to/neo4j
export SF1_DIR=/absolute/path/to/sf1/input
# LAB_ROOT/v 为含数据库驱动的 Python 虚拟环境
source ./env.sh
python3 prep.py
bash java.sh
taskset -c 0,1 bash import.sh 0 1
bash run-neo.sh 0 1
python3 layout.py
bash run-pg.sh 0 1
# 下列 python3 需具备 NumPy
OPENBLAS_NUM_THREADS=1 python3 analyze.py
```

prep.py 独立重建原始 F3 拓扑并对照 COPY 内容散列及 25 组距离集合，增加 Person 原始属性、KNOWS 时间戳，生成属性校验和。layout.py 只在停库副本上读 Block 1.1 的 128 B 记录。mkprobe.py 将只用于基准的代码注入 F3 源文件的构建副本，保留边的批量解码与末层点合批，访问属性时只走一次带快照和键核验的取行。构建副本、数据和二进制不进版本库。tests/g1/srcjava/bench/Walk.java 通过 Neo4j 当前节点与关系游标读取限定键。T 和 E 采用相同的关系选择器，避免路径切换干扰，两者都沿用 F3 的默认属性提示。T 不调用属性游标。

每张图 25 输入、每个输入 5 模式，固定种子随机化输入与模式顺序，每库预热 12 轮，主测 16 轮。PG 另跑 8 轮取行归因。samples.csv 的 ns 为服务端循环纳秒，e2e 为调用同一个诊断接口的客户端往返纳秒。vcount、ecount 对 PG 表示实际业务取行次数，对 Neo4j 表示属性读取次数。reads 对 PG 是循环中新增的 shared_blks_read，对 Neo4j 是游标跟踪器的 faults，均不代表设备读取次数。时间和、字符数、邻接项数及所有正式样本逐次验证。N 按 Unicode 码点计算姓名长度，V 与 E 分别用毫秒时间戳求和。先检查边属性再做访问位图去重，按去重后的结果点读取点属性。只跟随 KNOWS，混合图另四类边仅占存储和影响选路。未执行完整 SNB/Cypher 工作负载。

summary.csv 的组内 G1 至 G5 为五个起点中位数的平均，ALL 为 25 个起点中位数之和。ratio 为 PG / Neo4j，added 为相对于 T 的时间差。置信区间采用相邻两轮组成的 8 个块做引擎内配对、引擎间独立的 4000 次重采样。isolate.csv 记录 PG 另八轮的 VF、EF 取行对照。多列之差受运行波动影响，可以出现负的残差。历史归档的 SHA256SUMS 不会因重跑而自动更新。
