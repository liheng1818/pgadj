# openGauss 执行器约定与迁移清单

依据[架构设计原则 V1.0](design-principles.md)。当前 P1-1 实现见[多跳执行器说明](../../ports/opengauss/p0/P1-1.md)。C 和 C++ 均为核心开发语言。

## 接口与执行边界

- 客户端可以经 SQL 调用原生 `pgadj.cypher` 入口。服务端从解析到存储使用原生接口，常规入口、计划节点和异常分支都遵守同样的约定。
- 复用已有 Cypher 前端。绑定器解析变量、类型、作用域和属性。逻辑计划描述语义，优化器决定起点、展开顺序、方向、剪枝和属性读取时机。物理计划选择具体算子，保留成本和估算行数。每次执行或重扫在当前快照下绑定参数和物理引用。
- NodeScan、NodeSeek 获取可见起点。Expand(All) 枚举邻居，Expand(Into) 验证已绑定对端。DFS 保留路径和关系唯一性。仅能证明不影响可观察结果时才使用 BFS 去重剪枝。禁止把终点谓词错误地下推至所有中间点。
- 拓扑访问遵守[图存储约定](storage.md)。只为过滤、投影、排序和路径构造获取必要属性。保留平行边的多重性，不能以物理引用去重替代最终投影值去重。
- 在事务内维护属性和邻接。通过原生接口完成目录与索引查找、锁、DML、排序、聚合等工作。原生接口可用性须以目标 openGauss 构建实测为准。

## 存量迁移清单

以下路径在 `17e8e41` 中仍含历史依赖。表内替代方案为迁移目标。清理一个模块时需核对所有调用者，包含普通版、计划版和安装路径。

| 范围 | 重点检查文件（相对 ports/opengauss/p0） | 迁移目标及验收 |
| --- | --- | --- |
| 入口与元数据 | gateway.h、properties.h、match_scan.h | 原生参数解析和 Catalog/缓存接口，验证参数重扫、类型及 DDL 失效 |
| 起点与属性 | read.h、match_scan.h、match_batch.h | 原生 Ustore、UBTree 和 TID 读取，验证非唯一属性、空值、快照与纯拓扑零属性批读 |
| 结果处理 | match_stream.h、match_upper.h | 原生投影、类型比较、去重、排序和聚合，验证重复值、顺序、分页及内存上限 |
| 点边写入 | write.h、properties.h、properties.sql、install_edgeref.sql、retarget.sql | 原生锁、DML、双端更新，验证行搬迁、回滚及并发冲突 |
| 邻接维护 | install.sql、tree.sql、maintenance.sql | 原生晋升、分裂、降级与回收，验证旧快照和地址复用 |
| 依赖收尾 | spi7.h、p0.cpp、traversal.sql、graph_plan.sql 及上述安装脚本 | 移除 SPI 声明、SQL 函数体、匿名过程块和动态安装逻辑，保留声明式 DDL，验证全新安装和两种入口 |

## 检查方法

在仓库根目录执行下列命令。GitHub 源码 ZIP 解压后也可执行，只需 Make 与 Python 3，无需数据库实例。

```sh
make -C ports/opengauss/p0 check-architecture
```

检查器扫描 openGauss 服务端源码和安装脚本，以及当前构建复用的 Cypher 前端，排除测试和结果目录。新增共享编译单元时同步更新扫描范围。历史清单 `ports/opengauss/p0/tests/legacy-sql.txt` 按路径、类别、内容指纹和出现次数记录。重复增加同一行、替换为另一种 SPI 调用或修改已记录的过程体都会触发检查。

- 查看存量位置用 `python3 ports/opengauss/p0/tests/check_architecture.py --strict`。只要有匹配就返回非零。统计包含声明、引用、文本和过程体，不能作为运行时调用次数。
- 清理完成后用 `python3 ports/opengauss/p0/tests/check_architecture.py --prune`，复核清单只有删除，再运行检查。该选项遇到新增匹配会拒绝更新。
- 这是源码模式检查。它无法证明运行时零 SPI、无法穷举宏或字符串拼接，也不能判断 Join 的语义。代码审查还须检查调用链、编译产物、执行计划及实际游标访问。多跳回归应覆盖定长、变长、闭环和纯拓扑计数。外层 EXPLAIN 只显示一个 GraphMatch 不能单独证明内部实现符合要求。
