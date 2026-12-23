# pgadj 0.8-A · PostgreSQL 18 图存储生命周期原型

本仓库从空目录构建。代码以 PostgreSQL 18 服务器接口为基础，无 0.7 源码或动态库依赖。0.7.9-E10 已冻结，发布包与私有工作区快照的 SHA-256 见 `docs/E10.lock`。设计原文与原始待办表在 docs 下，阶段实测在 results 下。后续修改应单列新用例并保留已通过的回归。

## 范围

本阶段是实验性静态原型。使用普通持久化的 vertex、edge 两张 Heap，分别绑定一个 pgadj_bind 类型的维护索引。它们记录建图时扫描的索引根计数。三个独立 pgadj_store Relation 由 PostgreSQL 管理文件与缓冲区，元页上的图 ID、代号、Store 角色、格式、物理标识和布局均可核验。`pgadj.graph_status` 每次重新核验五个对象。两张 Heap 上的 ALWAYS 语句级触发器和索引插入保护会拒绝写入。建图、整图重建和拆除同步提交，旧读者通过关系锁保护。

**只在隔离测试实例使用。** 本阶段尚未物化 X1 邻接，未向规划器暴露可查 TID 路径，未实现在线增量维护、完整 MVCC 遍历或 Cypher。创建扩展会注册数据库级 DDL 事件触发器，要求管理员权限。请先用 `pgadj.drop_graph_index` 解除绑定再修改表或卸载。普通 VACUUM / ANALYZE 有专门回调，尚未承担未来 B–F 阶段的死边和版本清理。

## 从空集群复测

环境为 Linux、标准 8 KiB 页和每段 131072 块的 PostgreSQL 18、相同版本服务器头文件、系统 cc、binutils、Bash、Python 3、psycopg2。复测使用 Debian 布局的私有 PostgreSQL 目录，以下路径按机器安装位置替换。若前缀在系统目录，测试仅复制 PostgreSQL 18 的 lib 和 share 子目录。脚本不连接现有数据库。

```bash
export PG18_PREFIX=/usr
export PG18_INCLUDE=/usr/include/postgresql/18/server
export LC_ALL=C
bash tests/run.sh normal
bash tests/run.sh lab
```

两个模式顺序执行，均在本项目 build 下建立各自的临时 PGDATA、套接字与私有安装目录，只允许本机目录内的 Unix socket，退出时清理临时实例。工作目录请使用短路径以满足 Unix socket 长度限制。脚本会对**新建的临时集群**执行 immediate stop、恢复和离线校验。lab 使用稀疏文件验证 1 GiB 边界，文件系统需支持空洞且允许三个超过 1 GiB 的逻辑文件。单次测试的结构化结果在 `build/normal.json` 或 `build/passed.json`，失败时检查 `build/progress.json` 及 `build/last-server.log`，以进程返回码为准。不要并行运行同一工作目录的两套脚本。

normal 无 PGADJ_TEST，检查双图隔离、重建、重启、解绑及卸载。lab 额外编入边界写入、统计唤醒和创建中断点，函数只在 `tests/fixture.sql` 中注册。按正式安装规则提供 PGXS Makefile。当前实测使用 tests/build.sh 和私有 PG18 前缀，未向系统目录安装。

## 最小接口

以下流程要求在已安装普通版扩展的空实验库中执行。测试脚本已包含等价操作。列名与类型固定，业务层需要保证 ID 和端点约束。A 阶段只检查列类型、非空和 Heap 种类，不证明所有用户定义约束都满足完整图语义。

```sql
CREATE EXTENSION pgadj;
CREATE TABLE vertex(vid bigint PRIMARY KEY, label_id integer NOT NULL, prop text);
CREATE TABLE edge(eid bigint PRIMARY KEY, src bigint NOT NULL REFERENCES vertex,
                  dst bigint NOT NULL REFERENCES vertex, type_id integer NOT NULL);
INSERT INTO vertex VALUES (1,1,'x'), (2,1,'y');
INSERT INTO edge VALUES (1,1,2,1);
SELECT pgadj.create_graph_index('social','vertex','edge');
SELECT pgadj.graph_status('social');
SELECT pgadj.rebuild_graph('social');
SELECT pgadj.drop_graph_index('social');
DROP EXTENSION pgadj;
```

## 崩溃处理

普通事务回滚会删除新建对象。崩溃后可能留下未进入可见目录的物理页。A 阶段加入受限的离线恢复接口，默认只读候选清单。`SELECT * FROM pgadj.recover_unpublished()` 要求已结束恢复、默认表空间、页校验开启、READ COMMITTED、管理员、无其他客户端，并需短时独占注册表及取得 pg_class 的 SHARE ROW EXCLUSIVE 锁。调用会影响其他 DDL，只用于停写的实验环境。执行前需完成 CHECKPOINT 并复核候选。

在隔离测试中，显式参数 true 会再次核验身份并调用 PostgreSQL RelationDropStorage，在提交时登记删除，回滚可撤销。没有操作系统路径删除逻辑。只支持可识别的 A 版单页文件，检查本集群标识、数据库、表空间、文件号、页校验、角色、创建事务、图代、目录无引用，以及同组两张维护索引的证据。超过 100000 个事务的候选、缺少双维护页、无元页、非默认表空间、多页或身份不明的文件不自动处理。该辅助流程不能直接用于下一阶段的多页图数据。原始回归中故意引入一个无关未提交 Heap，回收程序保留该文件，退出时整个临时测试集群由脚本清理。

## 代码入口

| 位置 | 职责 |
|---|---|
| src/storage/page.c | 128B 头、元页、Generic WAL、身份验证、受限回收与实验注入点 |
| src/storage/store.c | 私有 Table AM、只允许维护的扫描、统计及行访问拒绝 |
| src/access/binding.c | 两个真实索引注册、授权构建、静态插入保护 |
| sql/pgadj--0.8.0.sql | 目录、依赖、事务化 DDL、触发器、状态复核 |
| tests/accept.py | A01–A10、A12，临时集群及多个真实会话 |
| tests/normal.py | A11，未编入故障钩子的普通构建 |

已知限制包括事件触发器的库级范围、依赖 PG18 内部 API、A 阶段禁止写入、无备库验证、无逻辑备份恢复验证。下一项为 B01–B05，先完成 C32/W64 固定槽和实际顶点、邻接入口的读回，再对非元页制定掉电与回收测试。

