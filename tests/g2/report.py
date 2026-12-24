from pathlib import Path
import csv,json,subprocess,shutil,sys,html,re
R=Path('results')
OUT=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path('../../../../output').resolve()
OUT.mkdir(exist_ok=True)
base='pgadj-0.8-G2'
def read(k):return list(csv.DictReader((R/(k+'.csv')).open()))
def j(k):return json.loads((R/(k+'.json')).read_text())
def table(cols,rows,l=1):
    return '| '+' | '.join(cols)+' |\n|'+'---|'*l+'---:|'*(len(cols)-l)+'\n'+'\n'.join('| '+' | '.join(str(i) for i in r)+' |' for r in rows)
def fv(x,k):return float(x[k])
def f(x,k,n=2):return f'{float(x[k]):,.{n}f}'
allrows=read('summary')
topo=read('topology')
space=read('space')
initial=read('initial')
gs=['KNOWS','MIXED']
names=dict(KNOWS='纯 KNOWS',MIXED='混合图')
arms=['T','V','N','E','VE']
labels=dict(T='纯拓扑',V='点时间戳',N='点姓名长度',E='边时间戳',VE='点和边时间戳')
def sel(g,a,q='ALL',s='loop'):
    return next(x for x in allrows if (x['graph'],x['arm'],x['query'],x['scope'])==(g,a,q,s))
def delta(r):return f'{100*(float(r)-1):+.1f}%'
def change(x,k='g2_over_g1'):return delta(x[k])
def pctci(x,k):return f"{change(x,k+'_lo')} 至 {change(x,k+'_hi')}"
def comp(x):
    n=4 if x['query']=='G1' else 3 if x['query']!='ALL' else 2
    return [f(x,k+'_ms',n) for k in ('g1','g2','neo')]+[change(x),f(x,'g2_over_neo',3)+'×']
def mib(x,k):return f"{float(x[k+'_bytes'])/1048576:.2f}"
def header(k):return [k,'G1 版 ms','G2 版 ms','Block ms','G2 较 G1','G2 / Block']
def summary(s):
    return table(['子图']+header('读取内容'),[[names[g],labels[a]]+comp(sel(g,a,s=s)) for g in gs for a in arms],2)
def results(g,s):
    return table(['查询']+header('读取内容'),[[q,labels[a]]+comp(sel(g,a,q,s)) for q in ['G1','G2','G3','G4','G5'] for a in arms],2)
def defaultcase(g):
    x=sel(g,'E');t=sel(g,'T')
    return f"""- **{names[g]}**的边时间戳遍历由 {f(x,'g1_ms')} ms 降至 {f(x,'g2_ms')} ms，减少 {f(x,'saved_pct',1)}%，加速 {f(x,'speedup',2)} 倍。同组 Block 历史值为 {f(x,'neo_ms')} ms。纯拓扑耗时变化为 {change(t)}。"""
def main_table():
    return table(['子图','比较项','目标上限','实测比值','95% 区间','点估计判定'],
        [[names[r['graph']],('纯拓扑' if r['arm']=='T' else '边属性')+(' / G1' if r['metric'].endswith('g1') else ' / Block'),
        f(r,'limit')+'×',f(r,'value',3)+'×',f(r,'ci_low',3)+'–'+f(r,'ci_high',3)+'×',
        '通过' if r['result']=='PASS' else '未达标'] for r in read('targets')],2)
def marginal():
    out=[]
    for g in gs:
        x=sel(g,'E')
        out.append([names[g]]+[f(x,k+'_added_ms') for k in ('g1','g2','neo')]+
            [f"{fv(x,'g2_added_ms')*1e6/3369458:.2f}"])
    return table(['子图','G1 额外 ms','G2 额外 ms','Block 额外 ms','G2 每邻接项额外 ns'],out)
def route_table():
    return table(['子图','布局','NODE MiB','RXD MiB','Dense MiB','合计 MiB','相对 G1'],
        [[names[r['graph']],{'G1':'G1 紧凑','initial':'内联首版','G2':'G2 最终'}[r['layout']]]+
        [mib(r,k) for k in ['node','rxd','dense','total']]+[f(r,'growth_pct',1)+'%'] for r in space],2)
def versions():
    return table(['子图','模式','首版 / 同轮 G1','最终版 / 同轮 G1'],[[names[r['graph']],labels[r['arm']],
      change(r,'initial_ratio'),change(r,'final_ratio')] for r in initial if r['arm'] in ('T','E','VE')],2)
def public():
    return table(['子图','查询','G1 ms','G2 紧凑 ms','G2 内联 ms','内联较紧凑','内联较 G1'],
          [[names[r['graph']],r['query']]+[f(r,t+'_ms',3) for t in ['g1','compact','inline']]+
           [change(r,'inline_over_compact'),change(r,'inline_over_g1')] for r in topo],2)
def split_cost(g):
    x=next(r for r in topo if r['graph']==g and r['query']=='ALL')
    return change(x,'compact_over_g1')
def explain(g):
    t=next(x for x in topo if x['graph']==g and x['query']=='ALL')
    return f"- **{names[g]}**开启内联相对 G2 紧凑版的 SQL 耗时变化为 {change(t,'inline_over_compact')}，95% 区间为 {pctci(t,'inline_over_compact')}。相对 G1 的变化为 {change(t,'inline_over_g1')}。"
z=j('g2filter')['G2-14'][0]
doc=f"""# pgadj 0.8-G2 边属性内联实测

**建议按关系类型选用。** 对每跳都需要读取 KNOWS.creationDate 的查询，内联能消除本次热测的边 Heap 取行。主要代价是索引占用增加，纯拓扑路径也有额外成本。只做可达性和度数查询时，建议保留紧凑布局。

{defaultcase('KNOWS')}
{defaultcase('MIXED')}

这里的时间是 25 个输入的服务端计时中位数之和。pgadj 两版在本次实验中交替执行。Neo4j Block 使用 0.8-G1 留存的同口径原始样本，采集时间不同，跨库倍数供参考。本文是 SF1 两个子图的专项热测，未执行完整 LDBC SNB、Cypher 解析或冷读。

## 1　验收目标与实际结果

{main_table()}

比值越小越快。目标适用于每个子图的 25 输入合计，不保证每个起点都满足。判定用点估计，若区间跨越门槛，则结论仍有不确定性。正式轮次中，两版 PG 的循环均无新增 shared_blks_read，Block 游标 faults 为零。

{summary('loop')}

每张图一次完整的 E 或 VE 模式会检查 **3,369,458** 条有方向的邻接项，包括后来被去重的路径。G1 对边 Heap 取行 3,369,458 次，G2 为 **0 次**，仍逐条读取可见性位。VE 还会为 135,426 个去重后的结果点读取 Heap，点属性没有覆盖。两个版本的四个业务主键索引扫描计数在计时期间均未增加。

### 读取一列要额外花多少时间

{marginal()}

同一引擎、同一子图内，用读边时间戳的总耗时减去纯拓扑总耗时。差值包含属性读取、循环分支和求和，受计时波动影响。只有与紧凑布局的总耗时一起看，才能同时计入索引变宽的成本。

## 2　空间与分层路由

{route_table()}

这里只汇总三个 Store 的 PostgreSQL 主文件，不含业务 Heap、主键、绑定元数据、临时排序文件及 WAL。每条 KNOWS 的两个方向各带 8 B，180,623 条边的净载荷为 2.76 MiB。实际增量还包括槽位与页面的填充、少量低度顶点的迁移，以及 Dense 叶页数量的变化。

{versions()}

首版把属性和键共同计入 2 KiB 的 RXD 限额，C32 单方向单类型在第 85 条边时提前晋升 Dense。最终版按拓扑字节选路，允许 RXD 为内联值使用 2,688 或 3,072 B 的槽位，每个 8 KiB 页面容纳 3 个或 2 个槽。C32 仍能容纳 126 条，第 127 条晋升。W64 为 84 和 85。多类型由总字节数和类型组决定。最终版也调整了批量解码，因此两轮间的变化包含两处改动。

## 3　常规 SQL 路径的纯拓扑对照

单独重建两张子图，按轮次和起点轮换三种执行顺序。SQL 直接消费常规 pgadj.bfs 的所有结果，聚合行数、顶点 ID 和距离，仅返回一行。这里计客户端往返，含绑定、结果物化与聚合。G1 和 G2 紧凑读取同一份无属性布局，G2 内联读取相同数据的另一套 Heap 与索引。结果无法与只计循环的门槛互相替代。

{explain('KNOWS')}
{explain('MIXED')}

{public()}

只升级到 G2、仍用紧凑布局时，两张图相对 G1 的常规 SQL 耗时分别变化 {split_cost('KNOWS')} 和 {split_cost('MIXED')}。这组对照显示，主要额外成本出现在开启内联之后。下一步可在同一 RXD 槽或 Dense 叶页内把属性集中放在键数组之后，纯拓扑扫描时只解码连续的键。应先按相同输入复测，再决定是否切换布局。

## 4　接口与一致性

每个图可指定一种关系的一个非键 bigint 列。此例的 type_id 为 1，未经双引号引用的 PostgreSQL 列名会折叠为小写。使用新实例、普通持久化 Heap 和独立事务运行 VACUUM。

```sql
VACUUM (FREEZE, ANALYZE) vertex;
VACUUM (FREEZE, ANALYZE) edge;

SELECT pgadj.create_graph_index(
    'social', 'vertex', 'edge', 'C32', 1, 'creationdate'
);
SET pgadj.enable_vm = on;

SELECT * FROM pgadj.walk_property('social', 15, 'BOTH', 1);
SELECT * FROM pgadj.walk_property_into('social', 15, 22, 'OUT', 1);
SELECT * FROM pgadj.bfs_min('social', 15, 5, 'BOTH', 1, {z['minimum']});
SELECT pgadj.last_scan();
```

- 原四参数接口保留紧凑布局。边绑定在 PostgreSQL 中登记 INCLUDE 列依赖。每条有向邻接项保留邻点、EID、根 TID、类型与方向，命中的类型在键后增加 8 B。C32 从 16 增至 24 B，W64 从 24 增至 32 B。数据经 PostgreSQL 8 KiB 页、共享缓冲区和 Generic WAL 管理。
- 低度顶点的 NODE 槽保持 80 或 104 B，可容纳 2 条带属性的邻接项或 3 条紧凑项。中度放在 Relationship XD，Dense 的分支只存键，叶页保存属性。点和边的权威数据仍在两个 Heap，不增设 Node XD。
- 只有冻结绑定、匹配的关系类型、有效载荷以及实时 all-visible 位同时满足时，才能使用内联属性。VM 默认关闭。未覆盖类型、VM 关闭或未命中、SQL NULL 及真实的 bigint 最小值都使用根 TID 取行，跟随 HOT、按快照复核键并读取属性。NULL 与最小值在返回时仍可区分。
- bfs_min 对每条边应用大于等于阈值的判断，然后进行顶点去重。NULL 不通过筛选。返回可达终点与满足条件的最短跳数，不含起点。原精确 CTID 接口仍需回表。
- 本版限 PostgreSQL 18 的独立实验实例、管理员、主库非串行化 MVCC 快照与冻结只读图。绑定期间禁止直接修改业务表。构建后要改变策略，需要解除绑定并重建。没有旧版原地升级脚本或在线更新支持。

## 5　新增验收与回归

前 13 组覆盖参数拒绝、INCLUDE 登记、构建前 HOT 链与非全可见回退、两种 ID 宽度、NULL、极值、自环、混合宽度、两级边界、平行边跨页、Dense 定位、VM 开关、BFS 谓词、DDL 与元数据保护、崩溃重放、无覆盖回退及两档扩展槽位。

第 14 组使用两份真实 SF1 数据，在普通构建上取 KNOWS 毫秒时间戳中位数 **{z['minimum']}** 为包含边界的下限，保留 {z['kept']:,} 条边。每图 {z['changed']} / 25 个输入的结果相对无过滤时发生变化。独立 Python BFS 与开启及关闭 VM 的 SQL 共 100 次终点和距离集合核对全部一致。每图检查 {z['examined']:,} 条邻接项，边取行从关闭 VM 时的 {z['examined']:,} 次降至 0 次。该组用于验证正确性，未用于上文性能结论。

复跑 normal、node、rxd、dense、vm、f1、f2、f3，分开验证默认构建、存储、可见性与遍历。测试集群停止后使用 pg_checksums 检查。原始记录与离线重算脚本在源码包中。

## 6　逐查询对比

查询编号 G1 至 G5 分别为双向 1、1–2、1–3、1–5 跳及出向 1–8 跳。每行是 5 个起点各自 16 次计时中位数的均值。表头 G1 版与 G2 版均指 pgadj 版本。查询 G1 很短，微秒量级差异容易受计时开销影响。

### 纯 KNOWS · 服务端循环

{results('KNOWS','loop')}

### 混合图 · 服务端循环

{results('MIXED','loop')}

## 7　诊断接口的客户端耗时

包含数据库请求和返回统计值的往返。PG 通过 psycopg2 调用，Neo4j 通过 Bolt 调用自定义过程。协议与返回封装不同，尤其影响短查询。

{summary('client')}

### 纯 KNOWS · 客户端

{results('KNOWS','client')}

### 混合图 · 客户端

{results('MIXED','client')}

## 8　实验口径

- 纯图为 9,892 个 Person、180,623 条 KNOWS。混合图为 35,387 个点和 449,284 条边，增加兴趣、地理、工作、教育四类关系。两组都只沿 KNOWS 遍历，混合图用于观察其他关系对物理布局和选路的影响。
- 主测使用 PostgreSQL 18.7，C32，8 KiB 页，shared_buffers 128 MiB，work_mem 8 MiB，关闭 JIT 与并行查询，启用 fsync、同步提交、页面校验和与整页写入。Neo4j Community 2026.11.0 的 block-block-1.1 历史结果使用 128 MiB page cache、512 MiB Java Heap。两次采集的容器配额均为 2 CPU 和 8 GiB，进程绑定 CPU 0、1。业务数据与索引落盘，测量时已预热。
- 预热 12 轮，正式 16 轮。每轮 25 个输入 × 5 种模式。两个子图合计 8,000 次正式 PG 调用，复用 4,000 次正式 Block 调用。原始输入散列、终点与距离、考察边数、点与边的属性和均已核对。主测 E 是在去重前累加边时间戳，独立筛选验收另列。
- 每次 PG 比较都在同一后端交替运行两套库。旧版 629a8c5 提供 G1 读取代码，紧凑图由当前构建器写出并核对三个文件的历史大小。第一次联合加载时，两个库存在同名 C 符号，旧探针在预检中崩溃。该实例在计时前废弃。独立绑定库内符号并检查重定位表后，在新实例从头运行。初版和最终版分别留档。另一次混合图计时结束后，运行中的启动脚本被修改，未能完成页面校验，该批次剔除并完整重跑。
- 95% 区间以相邻两轮为一个块，按块重采样 4,000 次。两个 PG 版本保持轮次配对，Block 样本独立重采样。区间只反映各自采样内的波动，无法消除跨时段机器负载差异。没有把微基准推及完整业务负载。
"""
for item in ['samples','summary','seeds','rounds','targets','space','topology','initial','acceptance']:
    shutil.copyfile(R/(item+'.csv'),OUT/(base+'-'+item+'.csv'))
(OUT/(base+'.md')).write_text(doc)
Path('../../docs/G2.md').write_text(doc)
body=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=doc.encode()).decode()
body=re.sub(r'<table[^>]*>',r'<div class="scroll"><table>',body).replace('</table>','</table></div>')
body=re.sub(r'<colgroup>.*?</colgroup>',r'',body,flags=re.S)
css=Path('../g1/report.py').read_text().split('css="""')[1].split('"""')[0]
css+=""".links{display:flex;gap:8px;flex-wrap:wrap}a{background:#e9f5f2;border-radius:6px;padding:6px 12px;font-size:14px}a:first-child{background:#006c61;color:white}pre{overflow:auto;padding:16px;color:#f6fbff;background:#173447;border-radius:5px}.old{color:#8296a2}.plot{grid-template-columns:75px auto}.bar{width:calc(100% - 70px)}.bar i{height:11px}td:not(:first-child),th:not(:first-child){text-align:right}code{overflow-wrap:anywhere}.scroll{overscroll-behavior-x:contain}.links{margin-top:1rem}"""
nav='<nav class="links">'+''.join(f'<a href="{base}{file}" download>{label}</a>' for file,label in [
 ('.zip','源码与全部数据'),('-summary.csv','逐项对比 CSV'),('-topology.csv','SQL 对照 CSV'),('-space.csv','空间 CSV'),('.md','Markdown')])+'</nav>'
chart='<aside><div class="cap">边时间戳读取 · 25 个输入合计 · 服务端耗时，越短越好</div><div class="grid">'
maximum=max(fv(sel(g,'E'),'g1_ms') for g in gs)
for g in gs:
    chart+=f'<section><b>{names[g]}</b>'
    for tag,label,color in [('g1','G1 版','old'),('g2','G2 版','pg'),('neo','Block','neo')]:
        t=fv(sel(g,'E'),tag+'_ms')
        chart+=f'<div class="plot"><span>{label}</span><div class="bar {color}"><i style="width:{100*t/maximum:.2f}%"></i>{t:,.1f}</div></div>'
    chart+='</section>'
chart+='</div></aside>'
body=body.replace('</h1>','</h1>'+nav+chart,1)
page='<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-G2 · 边属性内联实测</title><style>'+css+'</style></head><body><main><header>PGADJ　/　SF1　·　POSTGRESQL 18.7　×　NEO4J BLOCK</header>'+body+'</main></body></html>'
(OUT/(base+'.html')).write_text(page)
print('report',len(doc),len(page))
