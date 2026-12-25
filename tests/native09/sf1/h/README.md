# 0.9-H 热测与对照复核

本目录沿用 [0.9-G 基准](../README.md) 的输入、查询、校验、驱动与计时规则。0.9-H 的正式计时使用统一入口，额外测试只作诊断。历史 Block 和 L5 对照来自 [c78d3c9](https://github.com/liheng1818/pgadj/tree/c78d3c9/tests/native09/sf1/results)，并保留当时的全部热测样本。对照没有混入 H 样本。

## 离线核验

在仓库根目录运行 `python3 -B tests/native09/sf1/h/verify.py`。仅依赖标准库。它复核查询哈希、参数及顺序、结果、实际计划、写入计数、物理尺寸和校验和，并重建 [逐项表](results/per-query.csv)、[分参数数据](results/cases.json) 和 [统计汇总](results/summary.json)。胜出数是时延更低的查询或参数数量，没有设置显著性门槛。

## 从头复测 H

按[主说明](../README.md)设置环境变量。在有完整 Git 历史的新工作副本中，使用独立的新目录运行。无需升级或启动旧数据库。

```bash
suite="$PWD/tests/native09/sf1"
dir=$(mktemp -d "$LAB_ROOT/pgadj-h-XXXXXXXX")
(cd "$dir" && PGADJ_H_CONTROLS=1 bash "$suite/run_pg.sh" pg09)
python3 -B "$suite/h/verify.py" "$dir/tests/l5/results"
```

正式样本在 PostgreSQL 18.7 上取得。构建脚本从当前 HEAD 取代码，使用干净实例。实测从同一套新建 SF1 Heap 和三份 Store 开始，开发阶段之间停库切换实验构建，正式测试在写入前完成全部只读操作。本报告保存三个阶段的中间读测，复核脚本接受三个可选的额外参数，依次为 H3、H5、H6 的结果目录。

## 专项对照

[paired.py](paired.py) 在正式读测完成后单独运行。每轮将 25 组查询和参数打乱，再对每一组随机排列六种执行方式。所有方式均验证相同答案。开关调整和采集计划在计时之外。共 3 轮预热、7 轮正式测试，1,500 条样本，另采集 150 份实际计划。每个模板按 5 组参数分别取正式样本中位数再求均值。

| CSV 字段 | 执行方式 |
|---|---|
| scalar | 关闭批量邻接读取与聚合融合，保留当前构建的去重、起点筛选和内存优化 |
| batch | 开启批量读取和适用的 NODE 页分组，关闭融合 |
| fusion | 开启聚合融合，保留逐项邻接读取 |
| both | 两项都开，并允许有序 NODE 页分组 |
| unsorted | 两项都开，关闭 `enable_sorted_routes`。仍按原有方式排序，但逐点访问 NODE |
| cursor | 同一 H 构建中的旧三参 `cypher_native` 游标。真正的 L5 版本时延单列在正式对照中 |

`paired.json.gz` 的样本字段依次为轮次（从 0 开始）、查询 ID、参数序号、执行模式、纳秒、结果计数。[paired.csv](results/paired.csv) 每行是一组参数的六个中位数。单独对照的缓存局部性与 33 项混合读测不同，不能混合计算。

## 验收脚本

执行 [run.sql](../../run.sql) 会覆盖以下场景。

- [H1、H3、H4、H6](../../h_batch.sql) 验证 Dense 与稀疏邻接、可见性检查、内存不足时回退、小型哈希表向位图切换、NODE 页分组和跨标签的同值业务键。
- [H2、H5](../../h_fusion.sql) 验证聚合融合、空输入、NULL、复合键、别名、分组、计数变体、端点标签过滤和 LIMIT 屏障。
- [H7](../../h_mapping.sql) 验证映射复用、等行数替换、关闭缓存和回滚。
