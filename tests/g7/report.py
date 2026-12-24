from pathlib import Path
import csv,json,html,re,sys,shutil,subprocess
out=Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True,parents=True)
name='pgadj-G7'
R=Path('results')
def table(key):
    return list(csv.DictReader((R/(key+'.csv')).open()))
def ms(r,k):return f'{float(r[k]):.3f}'
def pct(r,k):return f'{float(r[k]):+.2f}%'
def ci(r):return pct(r,'lo')+' 至 '+pct(r,'hi')
for key in ['summary','inputs','topology','routes','repeat','effects']:
    shutil.copyfile(R/(key+'.csv'),out/(name+'-'+key+'.csv'))
summary=table('summary')
cases=table('inputs')
repeat=table('repeat')
routes=table('routes')
effects=table('effects')
topo=table('topology')
valid=json.load(open(R/'validation.json'))
def lines(it):return '\n'.join(it)
def mainrows():
    for r in summary:
        yield f"| {r['query']} | {r['inputs']} | {ms(r,'g6')} | **{ms(r,'g7')}** | {ms(r,'neo')} | {pct(r,'saved_pct')} | {ci(r)} | {r['wins']} / {r['wins_vs_neo']} |"
def details():
    for r,d in zip(cases[:8],routes[:8]):
        a=json.loads(r['params'])
        how='最后一跳反查' if int(d['reverse_probes']) else '第二跳足够'
        yield f"| {r['case']} | {a['firstName']} | {d['targets']} | {r['rows']} | {how} | {ms(r,'g6')} | {ms(r,'g7')} | {ms(r,'neo')} | {pct(r,'saved_pct')} |"
def grouped():
    names={'all':'全部 8 组','reverse':'需第三跳的 2 组','early':'第二跳结束的 6 组'}
    for r in repeat:
        if r['group'] not in names:continue
        yield f"| {r['rounds']} | {names[r['group']]} | {ms(r,'g6')} | {ms(r,'g7')} | {pct(r,'saved_pct')} | {ci(r)} |"
def topo_rows():
    for r in sorted(topo,key=lambda x:int(x['rounds'])):
        yield f"| {r['graph']} | {r['query']} | {r['rounds']} | {ms(r,'g6')} | {ms(r,'g7')} | {pct(r,'change_pct')} | {ci(r)} |"
def controls():
    for r in effects:
        if r['base']!='g6':
            yield f"| {r['query']} | {r['base']} | {ms(r,'base_ms')} | {ms(r,'g7')} | {pct(r,'saved_pct')} | {ci(r)} |"
def latency():
    for r in summary:
        yield '| '+r['query']+' | '+' | '.join(ms(r,k) for k in ('g6_p95','g7_p95','first_half','last_half'))+' |'
def pct_saved(r):return f"{float(r['saved_pct']):.2f}%"
s0=summary[0]
ag=next(x for x in repeat if x['group']=='all' and x['rounds']=='160')
er=next(x for x in repeat if x['group']=='early' and x['rounds']=='160')
narrow=[x for x in topo if x['rounds']=='48' and x['query']!='ALL']
confirm=[x for x in topo if x['rounds']=='320']
assert len(confirm)==4
content=f"""# pgadj 0.8-G7  |  少量候选如何省下第三跳

**IC1 端到端耗时降低 {pct_saved(s0)}，从 {ms(s0,'g6')} ms 降至 {ms(s0,'g7')} ms。** 独立 160 轮复测降低 {pct_saved(ag)}。收益集中在两个需要走到第三跳的输入。其余六组在第二跳就已满足人数要求，复测耗时变化为 {-float(er['saved_pct']):+.2f}%，区间覆盖零。

本轮只改变遍历方向和计划选择。顶点与边仍存 PostgreSQL Heap，继续使用 NODE、Relationship XD 和 Dense 三个 Store，属性沿用 Inline、Direct TID 和 Batch TID。没有增加第四个 Store。本报告覆盖 SF1 静态子图的 4 条业务查询、2 条属性专项以及两组图上的 G1–G5。不能据此推算完整 LDBC SNB 吞吐量。

## 1　端到端查询

每个输入先取客户端热测中位数，再对同一查询的所有输入等权平均，单位 ms。节省比例为 1 − G7/G6。最后一列是 G7 中位数分别低于 G6 和 Block 的输入个数。区间只比较本轮配对的两个 PostgreSQL 版本。

| 查询 | 输入 | G6 | G7 | 历史 Block | 节省 | 95% 区间 | 胜 G6 / Block |
|---|---:|---:|---:|---:|---:|---:|---:|
{lines(mainrows())}

历史对照为 Neo4j Community 2026.11.0 的 block-block-1.1。逐项核对数据清单、输入参数、完整返回值摘要、资源配额及存储格式后，复用 12 轮预热和 16 轮正式记录。本轮没有重启 Neo4j。两库使用各自的驱动、协议和查询计划，测量时段及调度不同。历史 Block 更适合作为延时参照，不能用跨库差值直接估算索引或回表的成本。

## 2　IC1 为什么只在两个输入上大幅改善

IC1 从业务 ID 找起点，按 firstName 筛出候选。只在 KNOWS 关系中搜索一到三跳的最短距离，按距离、姓氏、业务 ID 排序并截取前 20 人。查询还会返回个人资料、城市、学校和工作单位。这些步骤都包含在计时内。编号为本次输入顺序。

| 组 | 名 | 候选 | 返回 | 实际执行 | G6 | G7 | 历史 Block | 节省 |
|---|---|---:|---:|---|---:|---:|---:|---:|
{lines(details())}

| 组 | 第二跳前沿 | 尚未命中 | 反向查点 | 反向检查边 | 新增命中 | G6 检查边 | G7 检查边 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 · Chau | 2,740 | 6 | 6 | 5 | 4 | 163,503 | 3,475 |
| 8 · Mark | 2,493 | 7 | 7 | 15 | 7 | 159,539 | 3,343 |

两例检查的边合计减少 **97.89%**。检查边数来自计时外单独重放的候选阶段，按可见性图检查计数，含反向部分。这里没有边 Heap 回退。这项计数不等于磁盘读取页数。同一输入在所有策略下的候选 VID、距离和最终结果摘要一致。

### 独立复测

40 轮主测中，IC1 同时运行两版及三个显式策略。160 轮复测只交错运行 G6 和 G7，使用新实例及独立随机种子。两次结果分列。查询组合和运行时段变化会改变绝对时延。

| 正式轮数 | 分组 | G6 | G7 | 节省 | 95% 区间 |
|---:|---|---:|---:|---:|---:|
{lines(grouped())}

重要限制是输入分布。本组 8 个输入中仅有两例明显受益。如果实际业务几乎总在第二跳结束，就没有证据表明本轮会带来同等收益。

## 3　图感知优化器如何选择

原有 7 参数 `pgadj.bfs_candidates` SQL 保持不变。规划阶段只处理扩展自身符合条件的单个集合返回函数。通过 SUPPORT 和 set_rel_pathlist_hook 提供 CustomPath，与 PostgreSQL 的 FunctionScan 一起参加 add_path 成本竞争。关联的 LATERAL、WITH ORDINALITY、参数化路径、可变参数表达式等保留普通路径。

1. 规划器按默认扇出 16 和最大深度 D 估计最后待扩展的一层，宽度上限为 100 万。比较前沿宽度和 4 × 候选数 + 8 的成本。IC1 的宽度估计为 256，候选估计为 10，因此 8 组都选了 Custom Scan。IC11 宽度估计只有 16，16 组都保留普通路径。
2. 执行器先正向逐层扩展。结果够用时返回该层全部并列项，SQL 再排序截取。如果还差最后一跳，只有在 4 × 实际剩余目标 + 8 小于当前前沿且原始数组长度不超过前沿的 64 倍时，才从剩余目标反查。IN 与 OUT 对调，BOTH 保持双向。
3. 每个目标只需找到一条连到已访问集合的有效边。已发现的点都在 D−1 跳以内，未发现的目标如果能接上这条边，最短距离必为 D。反查命中不会写入已访问集合，避免后面的目标多走一跳。保留顶点与边的独立可见性检查及 TID/HOT 回退。

这是固定深度的最后一跳优化。它仍需正向计算前 D−1 层，不包含任意深度的通用双向最短路，也没有自动改写任意 Cypher 或 SQL。

### 估算误差与修正

G7-C 初测将未知数组的默认估计 10 同时用于选路和输出行数。IC1 的实际候选数为 10 至 254。第 3 组计划因此在下游选择了嵌套循环，对 links 的同一处扫描执行了 20 次。六组提前返回输入的独立复测平均慢 2.47%。

G7-D 保留选路先验，只在数组本身可以确定长度时，用它估算候选输出行数。未知数组保留 PostgreSQL 函数默认的 1,000 行。第 3 组下游恢复哈希连接，这处扫描降至 1 次。最终复测六组的区间覆盖零。1,000 仍是保守回退值，不代表准确的基数预测。两阶段分时测量，不能把时延差全部归给这次修改。

### 同版显式策略对照

第八个参数可选 forward、meet 或 auto，分别代表正向、需要最后一跳时反查、运行时自适应。三种方式都保留提前停止。表中 G7 为原有 7 参数调用，节省比例按 1 − G7/显式策略计算。

| 查询 | 对照策略 | 对照 ms | G7 ms | 节省 | 95% 区间 |
|---|---|---:|---:|---:|---:|
{lines(controls())}

IC1 的主要收益可由同一版本的正向对照复现。显式反查和显式 auto 与自动计划的差异未超出本轮波动。IC11 的显式反查比自动计划更快，说明目前的两跳选路仍有优化空间。显式调用也会改变 PostgreSQL 函数的计划估算，这项比较包含相应的下游成本。

```sql
EXPLAIN (ANALYZE, BUFFERS)
SELECT * FROM pgadj.bfs_candidates(
  'social', 15, 3, 'BOTH', 1, ARRAY[501,502,503]::bigint[], 1
)
ORDER BY distance, neighbor;
```

上面使用示意 VID。查看 Estimated targets、Estimated frontier、Forward cost、Adaptive cost、Traversal、Reverse edges 和 Reverse hits 即可区分选中的计划与实际执行的方向。`pgadj.enable_candidate_path` 关闭时不增加 CustomPath。`pgadj.candidate_fanout` 设置扇出先验。切换参数后应重新规划缓存语句。


## 4　属性读取与尾延时

- IS3 的 1,689 条好友关系从图索引读取创建时间，边 Heap 取行次数为零。顶点 ID 和姓名从 Heap 获取，其中 1,041 个目标点用 Direct TID，648 个合并为 223 个页组。IS1 返回单个用户资料和城市，IC11 查询两跳内指定国家、年份条件下的工作记录。
- BN 和 BH 采用同一批两跳起点。BN 汇总姓名长度，68,336 行中有 67,295 行批量读取，合成 4,055 个页组。BH 汇总创建时间，68,336 个值全部命中 NODE 内联。两者读取的列和计算工作不同，不能直接相减来估算一次 Heap 访问耗时。
- 本轮没有强制回表。计时后单独采集的执行计划均无 vertex_pkey 查询，Shared Read Blocks 均为零。通过属性索引定位起点和筛选姓名的工作仍然存在。IC1 的提升来自避免大规模扩展，无法用来证明增加属性 Store 的收益。

下表的 P95 按每条查询的全部正式样本混合统计，包含不同参数的难度差异。前半、后半分别取 20 轮，按各输入的中位数等权平均。

| 查询 | G6 P95 | G7 P95 | G7 前半 | G7 后半 |
|---|---:|---:|---:|---:|
{lines(latency())}

## 5　纯遍历保护性回归

KNOWS 为 9,892 个点、180,623 条边。MIX 为 35,387 个点、449,284 条边。两图均只遍历 KNOWS，混合图额外存储其他关系。G1 至 G4 为 BOTH 的 1、2、3、5 跳，G5 为 OUT 的 8 跳。每项 5 个起点。逐输入验证完整 VID 与距离摘要，计时返回聚合结果。历史 Neo4j 纯遍历内核过程的返回口径不同，这里只比较 PostgreSQL 的两个版本。

**本表变化率为 G7/G6 − 1，正值表示变慢。** 首轮预热 8 轮、正式 48 轮，ALL 为每张图各 25 个输入的汇总。首轮最大回退 {max(float(x['change_pct']) for x in narrow):.2f}%。对区间上界超过 5% 的 4 项各独立复测 320 轮，其中 KNOWS 五跳仍有约 2% 回退。MIX 两跳另保留 160 和 640 轮复测，以检查早期版本曾出现的波动。各复测均单独预热 12 轮，未与首轮混合。5% 目标用于这些固定输入的观测值，不构成对未来负载的承诺。

| 图 | 项目 | 轮数 | G6 | G7 | 耗时变化 | 95% 区间 |
|---|---|---:|---:|---:|---:|---:|
{lines(topo_rows())}

## 6　验收与复现

| 阶段 | 新增组数 | 主要检查 |
|---|---:|---|
| A　最后一跳反查 | 4 | C32、W64、方向、平行边、空洞、重复、并列、非法策略以及 360 次随机参考对照 |
| B　成本竞争 | 4 | 显式数组、成本切换、禁用、CTE、准备语句、关联和序号语义回退 |
| C　执行正确性 | 5 | 84 次带计划的随机对照、可见性图开关、隔离限制、游标、同一计划多次执行、无关同名函数 |
| D　估算修正 | 3 | 子查询数组、通用计划、字面量数组和截止层并列 |

- 10 套回归共 {sum(valid['regression_records'].values())} 条记录，其中 G7 为 16 组、23 条记录。4 个阶段各自保留快照。最终数据及分阶段验收共 {valid['checksum_runs']} 次离线页校验，坏校验和为零。离线验证器另拒绝 {len(valid['rejected'])} 类故意损坏的样本。
- 业务图包含 35,387 个点、458,693 条边和 9,892 人，来自 LDBC SNB SF1 子图。正式业务样本加上策略和属性对照共 9,920 次客户端计时，独立 IC1 复测 2,560 次。所有查询都在磁盘数据库上运行，只做热测。合成 F3-04 验收的 VM 边界用临时内存表空间，未参与性能统计。
- PostgreSQL 18.7，8 KiB 页，shared_buffers 128 MiB，work_mem 8 MiB。两核 CPU 配额，亲和 CPU 0、1，内存上限 8 GiB。开启 fsync、数据校验和、可见性图路径，关闭 JIT 和查询内并行。业务图使用常规 VACUUM ANALYZE。历史 Block 配置为 128 MiB page cache、512 MiB JVM heap，相同 CPU 和内存上限。
- G6 代码 ee4ff18，G7 代码 f367517。在同一后端对相同数据加载两版独立符号绑定的库。G6 仅改名可见性开关和函数引用。G7 原有业务 SQL 与历史 G6 自动模式逐条一致。预热后按输入随机排列，相邻两轮对调执行顺序。通过本机 TCP 从发出已准备语句计到客户端收齐结果。计时外核对结果摘要，IC1 无序学校和单位列表先规范顺序。
- 每次重采样以相邻两轮为一组，在所有输入和策略间保持配对，重复 4,000 次取分位数区间。区间只描述本机固定输入的时序波动，未校正多重比较。初测与最终结果分别留在 results/preD 和 results 下。步骤见 tests/g7/README.md。

## 7　下一步建议

优先改进 IC11 和两跳估算。对独立参数集统计首跳真实度数、未命中目标的度数与提前终止概率，分别校准正向扩展和反向探测的成本。重点验收高出度候选、未命中候选、通用计划参数变化和当前提前结束的六组 IC1。继续观察 KNOWS 五跳的约 2% 回退。当前实现限于冻结图、主库、非 SERIALIZABLE 的 MVCC 快照和管理员权限，尚未验证在线更新与并发写入。
"""

(out/(name+'.md')).write_text(content)
src=out/(name+'.md')
s=subprocess.check_output(['pandoc',str(src),'-f','gfm','-t','html5','--no-highlight','--wrap=none']).decode()
s=re.sub('<colgroup>.*?</colgroup>','',s,flags=re.S)
s=s.replace('<table>',"<div class='scroll'><table>").replace('</table>',"</table></div>")
panel='<figure><figcaption>IC1 端到端时间 <small>8 组输入 · ms</small></figcaption>'
for label,k in [('G6','g6'),('G7','g7'),('Block*','neo')]:
    value=float(s0[k])
    panel+=f'<div class="row"><span>{label}</span><div class="track"><div class="bar" style="width:{value/float(s0["neo"])*100:.3f}%"></div></div><b>{value:.3f}</b></div>'
panel+='<small>* Block 为相同 8 个输入的历史热测。</small></figure>'
s=s.replace('<h2',panel+'<h2',1)
s+='<h2 id="cases">全部输入与查询语句</h2><p>选择查询可展开每个输入的时延和实际使用的 SQL。单位为 ms。点击列名可以排序。</p>'
cmd=json.load(open('results/times.json'))['meta']['queries']
cypher=json.load(open('../ldbcprops/results/neo.json'))['meta']['queries']
for a in cmd:
    s+=f'<details class="query"><summary>{a} · 逐个输入与 SQL</summary><div class="scroll"><table class="sort"><thead><tr>'
    for key in ['编号','Person.id','返回行','G6','G7','Block','节省 %']:
        s+=f'<th><button type="button">{key} ↕</button></th>'
    s+='</tr></thead><tbody>'
    for r in cases:
        if r['query']==a:
            s+='<tr>'+''.join('<td>'+r[k]+'</td>' for k in ['case','personId','rows'])+''.join('<td>'+ms(r,k)+'</td>' for k in ['g6','g7','neo','saved_pct'])+'</tr>'
    s+='</tbody></table></div>'
    for arm,text in [*cmd[a].items(),('Neo4j Cypher',cypher[a])]:
        s+=f'<details><summary>{arm}</summary><pre>{html.escape(text)}</pre></details>'
    s+='</details>'
page='''<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj G7 · SF1 候选集反查</title>
<style>
*{box-sizing:border-box}body{margin:0;font:16px/1.78 system-ui,sans-serif;color:#172e40;background:#f4f6f7}main{margin:auto;max-width:1000px;padding:40px 56px 72px;background:#fff;border-top:5px solid #08786c}nav{display:flex;gap:9px;flex-wrap:wrap}nav a{font-size:14px;text-decoration:none;border:1px solid #c1d4d9;padding:4px 12px;border-radius:5px;color:#175452}nav a:hover{background:#eaf6f4}header{font:600 13px system-ui;letter-spacing:.14em;color:#08786c;margin:28px 0 5px}h1{font-size:clamp(23px,3.3vw,33px);margin:10px 0;line-height:1.43}h2{font-size:22px;margin:36px 0 12px;padding-top:16px;border-top:1px solid #d8e1e5}h3{font-size:18px}strong{color:#07685c}small{font-weight:400;color:#516473}p,li{overflow-wrap:anywhere}li{margin:10px 0}ul,ol{padding-left:24px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}td,th{text-align:right;padding:8px 10px;border-bottom:1px solid #dde5e8}td:first-child,th:first-child{text-align:left}th{background:#17384a;color:#fff}tr:nth-child(even){background:#f1f7f8}tr:hover{background:#e5f6ef}pre{padding:18px;overflow:auto;color:#dcf3ed;background:#152f40;border-radius:5px;font:14px/1.55 monospace;white-space:pre-wrap;overflow-wrap:anywhere}summary{cursor:pointer;color:#006c60}figure{font-variant-numeric:tabular-nums;margin:26px 0 0;background:#f4f8f9;padding:18px 22px;border-radius:8px}figcaption{display:flex;justify-content:space-between;font-weight:650;margin-bottom:12px}.row{display:grid;grid-template-columns:88px 1fr 56px;align-items:center;gap:12px;font-size:15px;line-height:2.3}.row b{text-align:right}.track{background:#e2eaed}.bar{background:#66808d;height:14px}.row:nth-child(3) .bar{background:#25829a}.row:nth-child(4) .bar{background:#058372}@media(max-width:680px){main{padding:20px 15px}figure{padding:14px}.row{grid-template-columns:70px 1fr 45px;gap:8px;font-size:14px}nav a{padding:4px 7px}h2{font-size:19px}}@media print{nav{display:none}main{padding:0}.scroll{overflow:visible}table{font-size:11px}figure,tr{break-inside:avoid}}
.query{margin:10px 0;padding:10px 14px;border:1px solid #d9e1e3;border-radius:5px}.query>summary{font-weight:650}button{font:inherit;color:inherit;border:0;cursor:pointer;background:transparent;padding:0}.scroll{margin:10px 0}.row{grid-template-columns:56px 1fr 64px}.row .bar{background:#067766}.row:nth-child(4) .bar{background:#82919e}</style><main><nav>'''
for suffix,title in [('.zip','源码和原始记录'),('-inputs.csv','88 组输入'),('-routes.csv','选路记录'),('-topology.csv','纯遍历'),('-repeat.csv','IC1 复测'),('-effects.csv','策略对照'),('-summary.csv','汇总'),('.md','Markdown')]:
    page+=f'<a href="{name+suffix}" download>{title}</a>'
page+='<a href="#cases">逐项查询 ↓</a></nav><header>POSTGRESQL 18　 /　 LDBC SF1　 /　 HOT CACHE</header>'
page+=s+'''</main><script>
document.querySelectorAll("table.sort").forEach(t=>t.querySelectorAll("button").forEach((b,i)=>{
 b.onclick=()=>{const body=t.tBodies[0],dir=b.dataset.dir==='1'?-1:1;
 b.dataset.dir=dir;Array.from(body.rows).sort((a,c)=>dir*(Number(a.cells[i].textContent)-Number(c.cells[i].textContent))).forEach(row=>body.appendChild(row))};
}));</script></html>'''
(out/(name+'.html')).write_text(page)
