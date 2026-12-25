# pgadj 0.8-L2 · NODE 内联属性按字段失效

基线 dbe36fe。L2 保持 PostgreSQL 18 的 Heap、三个图 Store、8 KiB 页、80/104 字节 NODE 和 24 字节旧根记录。VID 仍直接寻址。无 Node XD Store。仅用于新建实验库，安装版本号仍为 0.8.0。不要对旧库直接替换共享库或混用二进制版本。

## 1　可见性和读写协议

干净槽沿用 L 的 VM 和 Heap 判定。对发生非 HOT 换根的槽，按以下顺序处理。

1. 在写锁内取得单一 vset 目标列号。通过顶点绑定索引的 indkey 确认标量、附加整数和两个文本的列号。由表属性取得生成列信息。普通赋值以外的生成列可能有依赖，统一失效。写入仍限制在原有的受管接口内，禁止自定义触发器和重写规则。
2. 首次换根从原有覆盖中扣除变化字段。后续换根将保留位和新掩码取交集，回滚也只允许少命中。插入和复用 VID 时保留位为零。HOT 没有新根，绑定中的覆盖列由 PostgreSQL 索引列依赖保护。未覆盖字段的 HOT 更新可以继续沿用原有根。
3. 先追加旧根到顶点绑定索引，再在同一个 NODE 页的 Generic WAL 记录中发布新候选 TID、保留位和历史序号。属性更新不改写路由。事务提交前其他读者对真正修改的字段仍通过原生表 AM 找到旧版本。
4. 脏槽能使用的字段须从上一次安全构建或清理起一直未变，同时满足所在快照的成员资格、路由、类型、NULL 和长度规则。复用 VID 时插入路径清空全部保留位，避免跨实体复用属性。被修改的字段沿当前 TID 和旧根链重新做快照及实体核对。保留位不能代替行可见性。关闭 pgadj.enable_vm 时走 Heap。
5. Cypher 的 gx_attr 可以逐字段命中。批量投影和 GraphExpand 在整组字段都覆盖时跳过 Heap，否则仍以可见行投影。字段失效在读取副本中隐藏列号，保留原始长度。第二段文本的位置与第一段被屏蔽与否无关。失效期间若文本原本溢出，不会虚报命中。
6. VACUUM 继续检查写入冲突、可见行、VM、槽位身份与历史序号。只有安全重建完整覆盖后才恢复干净状态。关闭索引清理或存在旧快照时可延迟。追加的历史文件暂不在线缩小，显式 pgadj.compact 可重建。

### 物理编码

|位置|用途|
|---|---|
|TID 低 11 位偏移|Heap 行偏移，8 KiB 页的上界由编译期检查|
|偏移第 11–14 位|依次为标量、附加整数、第一段文本、第二段文本的保留位|
|偏移第 15 位|非 HOT 候选根标志，读 Heap 前去掉所有元数据位|
|脏槽第 8–15 字节的低 41 位|旧根序号，可覆盖每页 336 条记录的地址范围|
|同一字的高 23 位|有符号标量，范围 −4,194,304 至 4,194,303，NULL 独立编码|

原有标量超过可打包范围时，在换根期间保守地回表。干净槽仍可存完整 bigint。附加整数（常见为业务 ID）仍为 64 位。只有原有布局能容纳尾部覆盖时才有附加整数和文本内联。NODE 原有两个文本共享 32 字节。未增设通用的任意键值缓存。

### 诊断

~~~sql
SELECT pgadj.mutate('supply','vset',ARRAY[2]::bigint[],'t','新名称');
SELECT pgadj.node('supply',2)->'cover_invalid',
       pgadj.node('supply',2)->'retained_mask';
~~~

在 tests/k/driver.py 模型中，修改 t 后预期为 true 和 11（1 + 2 + 8）。保留掩码仅解释脏槽中仍有资格命中的字段。干净槽返回 0，须结合 cover_invalid 使用。具体读次数看 EXPLAIN ANALYZE 的 Vertex inline 和 Vertex heap。


## 2　验收与复现

|编号|检查项|
|---|---|
|F1|跨页改第一段文本，保留尾部整数、第二段文本和标量，检查未提交与已提交视图|
|F2|连续修改、回滚、业务 ID 自身变化，掩码只减不增|
|F3|空串、NULL、溢出、清理及关闭快速读取路径|
|F4|正负 23 位边界、完整 bigint 极值、NULL、BFS 和展开投影|
|F5|W64 不配置主标量，写入生成列的依赖字段|
|F6|新增未覆盖列且跨页换根时保留已有覆盖|
|F7|删除再用同一 VID 和标签，不继承旧属性或邻接|
|F8|保存点回滚后继续按当前快照判定，延后恢复内联|

原 L1–L15 仍核对每次答案。snapshot.py 的两处内联计数断言按新的预期调整。K 版写入、故障恢复和 J10/J11 回归沿用历史脚本。所有操作针对新建的临时集群，先在干净源码副本中复算已经归档的数据，重新跑测试会覆盖该副本的 results。

~~~bash
# 仓库根目录，普通系统用户，PG18_PREFIX 与 PG18_INCLUDE 已按 tests/l/README.md 导出
bash tests/build.sh normal
cd tests/l2
python3 -B report.py build/recomputed
set -eo pipefail
for t in smoke layers mvcc fault snapshot fields coverage mixed wide granular rebind retained
do
  bash small.sh "$t" | tee results/"$t".log
done
# 交错专项。L_LIB 和 L2_LIB 是 dbe36fe 与当前提交按相同参数编译的 pgadj.so 绝对路径
export L_LIB L2_LIB
bash paired.sh
# 需要另备与 tests/i/manifest.json 一致的 SF1_DIR
bash sf1.sh
bash build/cluster.sh old_snapshot.py | tee results/old.log
bash build/cluster.sh stop
~~~

复算用 Python 3 和 Pandoc。实测需要 PG18、C/C++、Python 3、psycopg2、Linux 的 CPU 0 和 1，以及足够空间。SF1 集群和图数据使用磁盘，临时排序目录在共享内存。old_snapshot.py 在独立写事务提交后先验证两个视图的 TID 和姓名。旧视图执行所有静态模板。focus.py 在旧视图、新视图和清理后执行 IC14 与 IS3，用原答案和按实际更名规则替换后的 IS3 答案分别校验。PGXS 记录另存为 results/pgxs.log。归档的 L 基线来自 tests/l/results。报告复算同时检查基线和 L2 的查询摘要、参数覆盖、样本数量和结果。
