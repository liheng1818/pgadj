# 0.8-G4 验收与 SF1 子图复现

## 离线核对

从源码根目录运行 `OPENBLAS_NUM_THREADS=1 python3 tests/verify_g4.py`。需 Python 3 和 NumPy。脚本校验C、D、E 三个阶段及 D 复测的 pgadj 原始数据、复用的 Neo4j 记录、输出摘要、取行计数和 10 个故意破坏的样本，并复算全部 CSV。过程不启动数据库。网页、Markdown 和 CSV 可在 tests/g4 下运行 `python3 report.py /path/to/output` 重新生成，需要 pandoc。

## 重新测量

在独立副本中进行，脚本会写入 results。归档的校验清单只对应这次采样。需要 PostgreSQL 18.7 的 Debian 目录结构，含服务端头文件、pg_visibility、pg_checksums，另需 C 编译器、binutils、Python 3、NumPy、psycopg2、zstd 和至少 1 GiB 空闲磁盘。请以非 root 用户在隔离测试机运行，5981 端口只绑定回环，实验实例使用 trust。计时脚本将测试库安装到新的临时目录，使用空白的 PG18 安装前缀，原目录不应已有 pgadj。准备的两份 SF1 子图按 tests/g1 的格式导入，源文件摘要见 tests/g1/results/input*.json。软件包不含 SF1 数据、数据库或二进制插件。

```bash
export LAB_ROOT=/absolute/path/to/lab
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export SF1_DIR=/absolute/path/to/sf1/input
cd tests/g1
source env.sh
python3 prep.py
cd ../g4
bash prepare.sh
bash regress.sh g4 g3 g2 normal vm node rxd dense f1 f2 f3
bash run.sh 0 1
OPENBLAS_NUM_THREADS=1 python3 analyze.py
python3 report.py /absolute/path/to/report
```

归档中的 G4 专项证据按阶段存在 results/phaseA 至 phaseE。最后一阶段包含前面所有用例。重新执行 regress.sh g4 会写到 results/g4.json 和 results/checksums-g4.txt。G3 读取器取自 571e377，阶段 C 来自 f038bdf，阶段 D 来自 4c05aa1，阶段 E 来自 0facd22。ZIP 附带前三者的 C 源码快照，Git 环境可用 git archive 导出。准备脚本为新旧代码分别构建共享库，用 -Bsymbolic 隔离内部符号，G3 使用独立的 prior.enable_vm 参数。构建和计时分开。G3 读取器在当前目录表和校验函数下读边覆盖的原布局，G4 关闭点覆盖也读这一份图。第二份图只增加点覆盖，所有图的 Heap 数据和装载顺序一致。

## 测量边界

- 25 组输入顺序随机，最终版 E 将 T、SQL、V 各拆成两个相邻执行的配对。g3 与 g4 配对，off 与 cover 配对。cover 是同一开启点覆盖的 G4 读取器做的独立计时。每组四次调用两份物理图各读两次。通过轮换两组的起始顺序和各组内的顺序来降低位置偏差。其他模式为两方对照交替顺序。12 轮预热后 16 轮主测。T 和 SQL 先取每轮三次中位数。每个输入在 16 轮再取中位数。G1 到 G5 各自为五个输入的均值，ALL 是 25 个输入中位数之和。区间按相邻两轮分块，配对重采样 4,000 次，Block 独立抽样。时间单位 ms。over_g3、over_neo 的分子是 g4_ms，over_off 的分子是 cover_ms。比值越低越好。阈值用未舍入的数值判断。
- loop 仅包含遍历循环和指定累加操作。client 包含同一诊断调用的客户端往返。sql 使用常规函数及聚合，SQL 汇总行数、VID 和距离，P 另汇总顶点时间戳。probe 只用于实验构建。TV 强制顶点逐个回表，保留边 VM 快速路径。G3 的 V 和两版的 N 采用既有 G1 回表探针，已复用槽，不能用 V 的差异估计对象复用收益。
- Neo4j 数据直接读取 tests/g3/results/neo0.json 和 neo1.json，核对其 SHA-256 和两端图、参数、结果及资源。维持原来的 bench.props 接口。改动查询、图、缓存策略或机器后不要套用该基线，按 tests/g3/README.md 重跑 Block 并独立归档。只有 T、V、E、VE、N 可跨库对照。P、SQL 和 TV 仅在 PostgreSQL 内比较。
- 样本、逐起点统计、诊断计数、关内联对照、验收标志、分阶段数据均附在 results 下。脚本为测试记录每次断言与原始测量。重新跑的数据可能因调度和缓存局部性变化而不同。

## 中间阶段的建图顺序测试

阶段 D 使用 G3、G4、off 三方轮换。额外的 G4_REVERSE=1 将建图顺序改为先关闭点覆盖再开启，单独复测 T、SQL 和 N。results/phaseD 和 results/reverse 保存两组 D 原始数据，crosscheck.csv 给出两次测量和等权几何平均比值。复测模式更少，两次差异可能有其他原因。最终 5% 判定始终使用阶段 E 的测量。

只复测 E 时无需改动中间阶段。复现 D 时，请在包的另一份副本根目录解压 tests/g4/phaseD.tar.gz，将 tests/g4/results/phaseD 下的 runner.py、instrument.py 拷贝为 tests/g4/pg.py 和 tests/g4/instrument.py，进入 tests/g4，先运行 bash prepare.sh，再分别运行 bash run.sh 0 1 和 G4_REVERSE=1 bash run.sh 0 1。前一次结果位于 results，后一次位于 results/reverse，单独归档以免覆盖 E。阶段 C 使用对应源码和相同的中间版脚本，仅运行第一组。

F3-04 的 256 MiB 无日志合成表用于 VM 边界正确性测试。本次在临时表空间内运行该单表，其他回归和所有 SF1 热测均使用磁盘。回归脚本默认均使用磁盘。
