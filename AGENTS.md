# pgadj 开发约定

修改 openGauss 版本或它复用的公共代码前，先读[核心架构设计原则 V1.1](docs/architecture/design-principles.md)。[决策 0002](docs/architecture/decisions/0002-kernel-exports.md) 已由项目负责人确认。历史实现和旧文档不构成例外。变更原则须先取得项目负责人明确同意，再记录新决策和版本。

- C 和 C++ 都可用于全部核心模块。无需为语言统一重写已有的原生实现。
- 禁止新增直接或间接 SPI、内部 SQL 执行、PL/pgSQL、PL/SQL 或其他过程语言逻辑。覆盖元数据、安装辅助、读写、索引和维护。安装保留声明式 DDL，客户端仍可用 SQL 调用原生入口。
- 拓扑逐跳沿 X1Ref 和原生邻接展开。禁止关系 Join、递归 SQL、逐跳业务键查找或边表查询。只有已独立产生的结果集确实需要组合时才允许原生 Join。
- 优先复用 openGauss 已导出接口，其次导出已有函数，再提供通用导出封装。仅在导出无法解决且已有回调不足时增加通用 Hook。禁止在内核中引入图语义或改变原有行为。使用调用方事务，禁止 NativeTransaction 或独立锁管理器。遵守[存储约定](docs/architecture/storage.md)和[执行器约定](docs/architecture/executor.md)。不引入针对某个 benchmark 的分支或算子。
- 修改后运行 `make -C ports/opengauss/p0 check-architecture` 和受影响的功能回归。清理旧依赖只能缩减历史清单，禁止给新增依赖放行。涉及多跳时检查执行计划和游标访问路径，涉及写入时验证事务与并发。

这些原则约束 openGauss 服务端。独立 PostgreSQL 版本、外部客户端和测试工具可沿用各自的实现方式，不能借它们绕过服务端约束。
