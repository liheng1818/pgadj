from pathlib import Path
import csv,json,html,re,sys,shutil,subprocess
out=Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True,parents=True)
name='pgadj-G6'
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
def wins(a):return sum(x['query']==a and float(x['g6'])<float(x['neo']) for x in cases)
def mainrows():
    for r in summary:
        a=r['query']
        yield f"| {a} | {r['inputs']} | {ms(r,'g5')} | **{ms(r,'g6')}** | {ms(r,'neo')} | {pct(r,'faster_pct')} | {ci(r)} | {r['wins']} / {wins(a)} |"
def timingrows():
    for r in summary:
        yield '| '+r['query']+' | '+' | '.join(ms(r,k) for k in ('direct','batch','g6','g5_p95','g6_p95'))+' |'
def detailrows(a):
    for r in cases:
        if r['query']==a:
            yield f"| {r['case']} | {r['personId']} | {json.loads(r['params']).get('firstName','')} | {r['rows']} | {ms(r,'g5')} | {ms(r,'g6')} | {ms(r,'neo')} | {pct(r,'change_pct')} |"
def toprows():
    for a in ['topology','repeat']:
        for r in table(a):
            yield f"| {r['graph']} | {r['query']} | {'48' if a=='topology' else '160 追加'} | {ms(r,'g5')} | {ms(r,'g6')} | {pct(r,'change_pct')} | {ci(r)} |"
content="""# pgadj 0.8-G6 · SF1 自动选路与业务查询

**IC1 的平均时延由 43.679 ms 降至 3.679 ms，IS3 从 0.955 ms 降至 0.826 ms。** IC1 有 6 个输入在第二跳已找到足够的同名好友。另 2 个输入仍需第三跳，均慢于历史 Neo4j Block。下一步应优先研究候选较少、需要完整三跳的查询。

## 端到端结果

在此前 SF1 业务子图上复测 4 个完整业务查询及 2 项属性专项。时间单位为 ms。按每个输入的正式轮次中位数取等权平均。节省百分比为 1 − G6/G5，正数表示加快。最后一列分别统计 G6 快于 G5 和历史 Block 的输入数。

| 查询 | 输入数 | G5 | G6 自动 | Block 历史 | 节省 | 节省的 95% 区间 | 胜 G5 / 胜 Block |
|:--|--:|--:|--:|--:|--:|--:|--:|
"""+'\n'.join(mainrows())+"""

IC1 为三跳同名好友，IS3 为好友列表，IS1 为个人资料，IC11 为工作经历查询。BN 是两跳姓名长度汇总，BH 是两跳点创建时间汇总。IS1、BN、BH 相对 G5 的区间跨过零，无法据此确认稳定提升。G5 已为 BN 使用批量 TID，为 BH 使用内联属性。

Block 使用之前的相同 88 组查询输入和答案摘要。Neo4j Community 2026.11.0 采用 block-block-1.1。两库均按完整返回结果计时。Block 数据属于独立时段，驱动、协议和请求调度也不同。表中跨库数字只说明这些固定查询的观察结果。

## IC1 的时间省在哪里

- **G5 的 VID 点查方案为 43.679 ms。** 它使用已有姓名索引和原生 BFS。取出前 20 名后，为每个好友分别查询城市、学校、雇主和机构所在地。
- **G6 保留全层 BFS 的对照为 7.726 ms。** 多个来源共享一次展开与属性投影，按源 VID 关联回原结果。SQL 一次聚合教育和工作经历。此步骤同时改变了 SQL 组织、图函数调用和属性访问，包含多种收益。
- **再接入候选集与整层早停，降至 3.679 ms。** 这一组合相对 7.726 ms 再降 52.4%。使用 PostgreSQL 上的 firstName 条件取得候选 VID，搜索时允许经过不同名的顶点。首次凑满 20 人的整层都会交给 SQL 按距离、姓氏、业务 ID 排序后取前 20。不会在同距离的第 20 行截断。
- 8 个参数各剖析一次，图函数调用合计从 **880 次降到 24 次**，邻居 vertex_pkey 查找从 **1,004 次降至 0**。起点、姓名等业务属性索引仍保留。组织与城市共 892 条顶点投影，其中 818 条按页批量读取，74 条直接读取。教育与工作等边列沿用原有边属性路径，576 条第一阶段边记录仍走 Heap。

下表为 IC1 的所有输入。最后一列计算 G6/G5 − 1，负数表示时延下降。

| 编号 | Person.id | 名 | 返回行 | G5 | G6 | Block | 时延变化 |
|--:|--:|:--|--:|--:|--:|--:|--:|
"""+'\n'.join(detailrows('IC1'))+"""

编号 1、8 分别返回 18 人和 10 人，未满足提前终止条件。两例检查了 163,503 和 159,539 条邻接记录，其余六例各约 3,300 条。值得验证小候选集合下从候选端反向搜索，或使用双向搜索。

## IS3 的收益

保留所有好友边及其创建时间，按创建时间降序、业务 ID 升序返回。16 个输入共有 1,689 条关系，均从已有边属性内联路径取得时间。1,689 次邻居 VID 主键查找全部省去。1,041 个目标点直接按 TID 取业务 ID 和姓名，另 648 个目标点合并为 223 个 Heap 页组。16 个输入中 15 个快于 G5，第 10 个输入从 0.739 增到 0.768 ms。

| 编号 | Person.id | 名 | 返回行 | G5 | G6 | Block | 时延变化 |
|--:|--:|:--|--:|--:|--:|--:|--:|
"""+'\n'.join(detailrows('IS3'))+"""

## 自动选路的独立作用

同一套 G6 SQL 中切换目标点属性读取模式，保持查询结果、边读取方式和候选策略一致。固定 Batch 仍保留安全与小层回退。P95 按所有正式样本混合计算，反映不同输入共同构成的长尾。

| 查询 | 固定 Direct | 固定 Batch | 自动 | G5 P95 | G6 P95 |
|:--|--:|--:|--:|--:|--:|
"""+'\n'.join(timingrows())+"""

1. **自动路径没有在每个业务查询中都胜出。** IC1 和 IS3 的自动路径与固定选项相比，差异区间均跨零。IS3 固定 Batch 的观测值还略低。IC1 的大幅改善主要来自重组查询、减少重复展开、候选过滤和整层早停。
2. **BN 的大规模投影适合批量读取。** 68,336 个目标点中，67,295 个按 4,055 个页组读取，1,041 个直接取行。自动比固定 Direct 节省 17.3%，与固定 Batch 的差距未超出波动范围。
3. **BH 的 68,336 个点属性全部内联命中。** 首轮通用五列接口耗时 1.681 ms，同轮 G5 为 1.597 ms。新增只返回 VID、距离和数值的三列接口后，在最终同轮对照下从五列的 1.652 降至 1.554 ms，减少 5.9%。与 G5 基本持平。
4. **IC11** 批量展开公司和工作关系，再按两跳好友集合过滤。16 个参数的图函数调用从 149 次降到 48 次，去掉 222 次邻居主键查找。工作起始年未在当前 KNOWS 覆盖策略中，445 条工作边按正常路径回表。

## 选路逻辑与接口

当前实现位于 pgadj 的图执行器，按实际到达的层或批次做运行时选择。IC1 等业务 SQL 显式调用新接口。普通 JOIN 与 Cypher 还没有接入自动改写，PostgreSQL 全局规划器也没有为这些路径做 CustomPath 成本竞争。

- **Inline** 用于请求的点属性全部由已经绑定的 bigint 覆盖、且对应 Heap 页对当前冻结图满足全可见条件的情形。单页 VM 未命中时，该页的点按根 TID 复核版本。未覆盖文本和数值一起请求时，从同一可见元组读取。
- **Direct TID** 适用于小批次、块号分散、投影暂存空间不足等情形。按根 TID 走 PostgreSQL Table AM，复用读取对象和元组槽。
- **Batch TID** 先按实际根 TID 的块号形成桶。对于可分组批次，记顶点数为 N、不同 Heap 块数为 P，当前启发式为 N ≥ 32 且 N − P > 12 + floor(N/4)。参数代表构桶、复制和重排的估计代价，还需在其他硬件、行宽和图分布上校准。非终止 BFS 层还受既有的 NODE 批处理门槛和预算约束。逐行检查 MVCC、HOT 链与键值，恢复发现顺序。批量展开还保留输入来源、平行边和重复起点。
- 三个 Store 的格式保持不变。NODE、Relationship XD、Dense 分别占 2,908,160、13,279,232、21,651,456 字节。点和边仍在 Heap。当前只支持管理员、主库、非 SERIALIZABLE 的 MVCC 快照与冻结图。未验证动态写入并发、冷读或跨代 TID 的有效性。

### 新接口示例

下例按业务 ID 定位起点，使用默认自动模式读取好友 ID、姓名及关系创建时间。完整查询在 tests/g6/queries.py。

```sql
SELECT f.vertex_value AS person_id, f.value1 AS first_name,
       f.value2 AS last_name, f.edge_value AS friendship_created
FROM pgadj.expand_project(
    'social',
    ARRAY[(SELECT vid FROM vertex WHERE label_id = 1 AND id = 32985348839299)],
    'BOTH', ARRAY[1], true, 'id', 'firstname', 'lastname'
) AS f
ORDER BY f.edge_value DESC, f.vertex_value;
```

pgadj.bfs_project 支持一列 bigint 和两列 text 或 varchar，pgadj.bfs_text 默认使用 auto。pgadj.bfs_vertex 的八参数版本支持列名、边属性下限和模式，旧签名保留。pgadj.bfs_candidates 的第七个参数指定所需结果数，调用方应按距离优先排序并执行 LIMIT，才能处理截止层的并列结果。pgadj.last_scan() 只描述最后一次图调用，多段查询使用独立重放核对各段统计。

## G1–G5 纯遍历回归

两组图各 25 个输入。下表按 G6/G5 − 1 计算，正数表示变慢。ALL 为各图 25 个输入中位数的平均。48 轮中有四项的区间上界超过 5%，另外使用 160 轮交错配对复核这四项，不合并样本。历史 Neo4j 的纯遍历专项使用内核过程，输出与该 SQL 不同，因此这里只列 G5 与 G6。

| 图 | 项目 | 正式轮次 | G5 ms | G6 ms | 时延变化 | 95% 区间 |
|:--|:--|--:|--:|--:|--:|--:|
"""+'\n'.join(toprows())+"""

全套回归中纯 KNOWS 图平均变慢 1.75%，混合图平均变慢 1.37%，最大全套单项变化为 +3.66%。追加复核没有发现稳定超过 5% 的回退。各次运行之间存在环境波动，不能据此保证其他数据规模和硬件上的表现。

## 试验口径与验收

- 业务子图来自 SF1，共 35,387 个顶点和 458,693 条边，含 9,892 个 Person 和 180,623 条 KNOWS。纯遍历另用此前的 KNOWS 与 449,284 边的混合子图。这里是静态热缓存专项，不是完整 21 项或官方 LDBC SNB 吞吐量成绩。
- PostgreSQL 18.7，磁盘数据库，8 KiB 页面，shared_buffers 128 MiB，work_mem 8 MiB。两核 CPU 配额，亲和 CPU 0、1，内存上限 8 GiB。开启 fsync、数据校验和、pgadj.enable_vm。关闭 JIT 和查询内并行。业务库常规 VACUUM ANALYZE。计时后独立采集的各执行计划共享缓冲读取均为零。
- G5 基线为 5e99054，在同一后端加载独立符号绑定的旧库并重命名其 VM 参数。业务 SQL 采用此前优化过的 VID 点查基线。G6 引擎为 744def1。预热 12 轮，正式 24 轮，按参数打乱执行顺序，下一轮反向。客户端 TCP 回环计时直到收齐结果。每次逐字段核对独立答案摘要，IC1 的学校与公司集合先规范顺序。95% 区间用相邻两轮配对重采样 4,000 次，仅描述当前固定输入的时序不确定性。
- Neo4j 的 12 轮预热和 16 轮正式结果从历史原始样本复算，已核对图文件清单、参数、输出摘要、资源配额和存储格式。本轮没有重跑 Neo4j。G5 与 G6 的正式结果分别来自相同的 56 个业务输入及 32 个专项输入。G6 前一轮性能和原始记录保存在 preD。
- 四个开发阶段新加 13 组 SQL 验收，共 43 条记录。覆盖内联部分失效、跨页离散与聚集、空值、长文本、重复来源、多重边、同层并列、非候选中转点以及窄列与边过滤组合。另验证 8 类故意损坏的计时或统计样本会被拒绝。G5 至 G2、VM、F1–F3 回归均通过。21 次停库校验零坏块。仅非计时的 F3 合成 VM 边界夹具使用临时内存表空间。
"""
(out/(name+'.md')).write_text(content)
src=out/(name+'.md')
s=subprocess.check_output(['pandoc',str(src),'-f','gfm','-t','html5','--no-highlight','--wrap=none']).decode()
s=re.sub('<colgroup>.*?</colgroup>','',s,flags=re.S)
s=s.replace('<table>',"<div class='scroll'><table>").replace('</table>',"</table></div>")
bars=''
for row in summary[:4]:
    w=float(row['faster_pct'])
    bars+=f"""<div class="row"><span>{row['query']}</span><div class="track"><div class="bar" style="width:{max(0,w):.3f}%"></div></div><b>{w:.1f}%</b></div>"""
panel=f'''<figure><figcaption>业务查询节省的时间比例 <small>G6 对 G5</small></figcaption>{bars}</figure>'''
s=s.replace('<h2',panel+'<h2',1)
s+='<h2 id="cases">全部输入与查询语句</h2><p>选择查询可展开每个输入的时延和实际使用的 SQL。单位为 ms。点击列名可以排序。</p>'
cmd=json.load(open('results/times.json'))['meta']['queries']
cypher=json.load(open('../ldbcprops/results/neo.json'))['meta']['queries']
for a in cmd:
    s+=f'<details class="query"><summary>{a} · 逐个输入与 SQL</summary><div class="scroll"><table class="sort"><thead><tr>'
    for key in ['编号','Person.id','返回行','G5','G6','Block','Direct','Batch','变化 %']:
        s+=f'<th><button type="button">{key} ↕</button></th>'
    s+='</tr></thead><tbody>'
    for r in cases:
        if r['query']==a:
            s+='<tr>'+''.join('<td>'+r[k]+'</td>' for k in ['case','personId','rows'])+''.join('<td>'+ms(r,k)+'</td>' for k in ['g5','g6','neo','direct','batch','change_pct'])+'</tr>'
    s+='</tbody></table></div>'
    for arm,text in [*cmd[a].items(),('Neo4j Cypher',cypher[a])]:
        s+=f'<details><summary>{arm}</summary><pre>{html.escape(text)}</pre></details>'
    s+='</details>'
page='''<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj G6 · SF1 自动选路</title>
<style>
*{box-sizing:border-box}body{margin:0;font:16px/1.78 system-ui,sans-serif;color:#172e40;background:#f4f6f7}main{margin:auto;max-width:1000px;padding:40px 56px 72px;background:#fff;border-top:5px solid #08786c}nav{display:flex;gap:9px;flex-wrap:wrap}nav a{font-size:14px;text-decoration:none;border:1px solid #c1d4d9;padding:4px 12px;border-radius:5px;color:#175452}nav a:hover{background:#eaf6f4}header{font:600 13px system-ui;letter-spacing:.14em;color:#08786c;margin:28px 0 5px}h1{font-size:clamp(23px,3.3vw,33px);margin:10px 0;line-height:1.43}h2{font-size:22px;margin:36px 0 12px;padding-top:16px;border-top:1px solid #d8e1e5}h3{font-size:18px}strong{color:#07685c}small{font-weight:400;color:#516473}p,li{overflow-wrap:anywhere}li{margin:10px 0}ul,ol{padding-left:24px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}td,th{text-align:right;padding:8px 10px;border-bottom:1px solid #dde5e8}td:first-child,th:first-child{text-align:left}th{background:#17384a;color:#fff}tr:nth-child(even){background:#f1f7f8}tr:hover{background:#e5f6ef}pre{padding:18px;overflow:auto;color:#dcf3ed;background:#152f40;border-radius:5px;font:14px/1.55 monospace;white-space:pre-wrap;overflow-wrap:anywhere}summary{cursor:pointer;color:#006c60}figure{font-variant-numeric:tabular-nums;margin:26px 0 0;background:#f4f8f9;padding:18px 22px;border-radius:8px}figcaption{display:flex;justify-content:space-between;font-weight:650;margin-bottom:12px}.row{display:grid;grid-template-columns:88px 1fr 56px;align-items:center;gap:12px;font-size:15px;line-height:2.3}.row b{text-align:right}.track{background:#e2eaed}.bar{background:#66808d;height:14px}.row:nth-child(3) .bar{background:#25829a}.row:nth-child(4) .bar{background:#058372}@media(max-width:680px){main{padding:20px 15px}figure{padding:14px}.row{grid-template-columns:70px 1fr 45px;gap:8px;font-size:14px}nav a{padding:4px 7px}h2{font-size:19px}}@media print{nav{display:none}main{padding:0}.scroll{overflow:visible}table{font-size:11px}figure,tr{break-inside:avoid}}
.query{margin:10px 0;padding:10px 14px;border:1px solid #d9e1e3;border-radius:5px}.query>summary{font-weight:650}button{font:inherit;color:inherit;border:0;cursor:pointer;background:transparent;padding:0}.scroll{margin:10px 0}.row{grid-template-columns:56px 1fr 64px}.row .bar{background:#067766}.row:nth-child(4) .bar{background:#82919e}</style><main><nav>'''
for suffix,title in [('.zip','源码和原始记录'),('-inputs.csv','88 组输入'),('-routes.csv','选路记录'),('-topology.csv','纯遍历'),('-repeat.csv','追加复测'),('.md','Markdown')]:
    page+=f'<a href="{name+suffix}" download>{title}</a>'
page+='<a href="#cases">逐项查询 ↓</a></nav><header>POSTGRESQL 18　 /　 LDBC SF1　 /　 HOT CACHE</header>'
page+=s+'''</main><script>
document.querySelectorAll("table.sort").forEach(t=>t.querySelectorAll("button").forEach((b,i)=>{
 b.onclick=()=>{const body=t.tBodies[0],dir=b.dataset.dir==='1'?-1:1;
 b.dataset.dir=dir;Array.from(body.rows).sort((a,c)=>dir*(Number(a.cells[i].textContent)-Number(c.cells[i].textContent))).forEach(row=>body.appendChild(row))};
}));</script></html>'''
(out/(name+'.html')).write_text(page)
