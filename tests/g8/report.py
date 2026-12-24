from pathlib import Path
import csv,json,html,re,sys,shutil,subprocess
out=Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True,parents=True)
name='pgadj-G8'
R=Path('results')
def table(key):
    return list(csv.DictReader((R/(key+'.csv')).open()))
def ms(r,k):return f'{float(r[k]):.3f}'
def pct(r,k):return f'{float(r[k]):+.2f}%'
def ci(r):return pct(r,'lo')+' 至 '+pct(r,'hi')
for key in ['summary','inputs','storage','counters']:
    shutil.copyfile(R/(key+'.csv'),out/(name+'-'+key+'.csv'))
def read(k):return json.loads((R/(k+'.json')).read_text())
def lines(rows):return '\n'.join(rows)
stats=table('summary')
cases=table('inputs')
totals=table('counters')
vol=table('storage')
def label(m):
    return 'KNOWS' if m[-1]=='0' else '混合' if m[-1]=='1' else ''
def latency(modes,block=True):
    head='|查询|输入|基线 ms|G8 ms|节省|95% 区间|'+('Block ms|' if block else '')
    items=[head,'|---|---:|---:|---:|---:|---:|'+('---:|' if block else '')]
    for z in stats:
        m=z['mode']
        if m not in modes:continue
        q=(label(m)+' '+z['query']).strip()
        if m.startswith(('multi','check')):q+=' · '+z['rounds']+' 轮'
        items.append(f"|{q}|{z['n']}|{ms(z,'base_ms')}|{ms(z,'g8_ms')}|{pct(z,'saved_pct')}|{ci(z)}|"+(ms(z,'neo_ms')+'|' if block else ''))
    return lines(items)
def storage():
    for mode,title in [('business','业务图'),('t0','KNOWS'),('t1','混合图')]:
        a,b=[r for r in vol if r['mode']==mode]
        save=1-float(b['total'])/float(a['total'])
        yield f"|{title}|{ms(a,'node')}|{ms(a,'rxd')}|{ms(a,'dense')} → {ms(b,'dense')}|{ms(a,'total')} → {ms(b,'total')}|{save:.2%}|"
def counters(mode,cols):
    for x,y in zip(totals[::2],totals[1::2]):
        if x['mode']!=mode:continue
        assert x['query']==y['query'] and y['arm']=='G8'
        yield '|'+x['query']+'|'+''.join(f"{int(x[c]):,} → {int(y[c]):,}|" for c in cols)
def sessions(m):
    from statistics import median
    d=read(m)['rounds'][12:]
    vals=[]
    for t in range(0,640,80):
        a,b=[sum(median(z[3] for r in d[t:t+80] for z in r['obs'] if z[1]==i and z[2]==k) for i in range(5)) for k in ('G7','G8')]
        vals.append(1-b/a)
    return '|'+label(m)+'|'+''.join(f'{v:+.2%}|' for v in vals)
def docs():
    return f"""# pgadj 0.8-G8 · 三个 Store 的空间与热查询开销

**在业务图上，原生图索引从 36.086 MiB 降到 29.633 MiB，节省 17.88%。** 省下的 826 个 PostgreSQL 页全部来自 Dense。NODE 复用现有槽位，读取两跳姓名的端到端时间减少 27.13%，IS3 减少 3.89%。混合图上，三跳和五跳计数分别快了 4.68% 和 4.14%。一跳、八跳和 IC1 尚无稳定提速证据。

建议保留三项实现，继续显式启用。IC1 在独立复测中慢了 3.67%，部分连接的一跳回退超过 5%，暂不把新布局设为默认。

## 本轮验证范围

- 使用 LDBC SNB SF1 静态数据的三个切片。业务图包括 35,387 个顶点、458,693 条边，运行 IS1、IS3、IC1、IC11 两短两长查询，加上 BN、BH 两个属性对照。合计 88 组输入。专项遍历在 KNOWS 图和混合图上各测 5 个深度，每个深度 5 个起点。
- G7 取自提交 `9826e2a`。同次编译并在两个新数据库内交替实测 G7 和 G8。沿用 G7 业务 SQL、参数、预期结果。专项遍历同时保留原聚合与针对 Block 返回形式的计数版本。未做强制回表或冷读。
- 复用 Neo4j Community 2026.11.0 的 `block-block-1.1` 热测。历史业务用例和原生 Cypher 遍历分别预热 12、18 轮，各计时 16 轮。核对图清单、结果摘要、引擎格式和资源配额。Block 计时与本轮的时期、执行计划、协议和客户端不同，适合作为端到端参照。未重跑 Neo4j，也没有两库可直接对齐的磁盘空间口径。
- 这是只读子集实验，未覆盖全部 21 条 LDBC 读查询或完整驱动负载。以下时间单位均为毫秒。**节省为正表示 G8 更快**，按 1 − G8 / 基线计算。除内联开关对照外，基线均为 G7。

## 1　哪些页省下来了

取 `pg_relation_size` 的主分支长度，单位 MiB。NODE 与 Relationship XD（RXD）在两版之间均不变。总计仅含 NODE、RXD 和 Dense，排除点边 Heap、其他索引、绑定对象、WAL 与数据库开销。

|数据集|NODE|RXD|Dense，G7 → G8|合计，G7 → G8|节省|
|---|---:|---:|---:|---:|---:|
{lines(storage())}

业务图的分阶段建库结果如下。最后两列取同一组 G4 遍历的五个起点求和，计数反映逻辑访问次数，热缓存下也会产生这类访问。

|阶段|Dense 页数|三库合计 MiB|G4 目录访问|G4 叶页访问|
|---|---:|---:|---:|---:|
|G7|2,643|36.086|4,700|8,580|
|G8-A 双向共页|1,842|29.828|4,700|4,585|
|G8-B 单页直达|1,817|29.633|225|4,585|
|G8-C 自适应内联|1,817|29.633|225|4,585|

1. **双向共页** 省下 801 页，占全部节省页的 97%。同一顶点、同一类型的出边和入边在编码宽度一致且能完整容纳时共享一张 8 KiB 叶页，两段分别有序。双向遍历可以只装入一次。超限和不适合合并的组保留独立叶页或树。
2. **单页直达** 再省 25 页，主要收益是跳过目录。单叶组在现有引用中使用保留槽号及类型方向信息，装页时核对归属、代次与类型方向。多页组仍然经过目录。
3. **NODE 属性内联** 不扩宽 C32 的 80 字节或 W64 的 104 字节槽位。邻接移至 RXD 后复用 48 字节尾部，8 字节记录列号、状态和长度，8 字节存 bigint，两列文本按顺序共享 32 字节。预算按字节计算，区分 NULL、空串和放不下的值，绝不截断。适应性来自顶点实际余量与请求列，热点列由建索引者指定。

## 2　正常业务查询及顶点回表

主测预热 12 轮，正式 60 轮。IS3 读取朋友 ID、姓名和关系时间。BN 汇总两跳内朋友的姓名长度。BH 汇总相同范围的创建时间，这个定长属性在 G7 已内联。

{latency(['business'])}

以下计数来自计时后每组输入重放一次。它们统计图算子取元组和内联的行数。IS1 只计相邻城市的 ID 读取，起点查找等普通 SQL 不计入。IC1、IC11 含多个图算子，`last_scan()` 仅能看到最后一次调用，因此不把它当成整条查询的计数。

|查询|顶点 Heap 行，G7 → G8|顶点内联行|边 Heap 行|批量回表行|直接回表行|
|---|---:|---:|---:|---:|---:|
{lines(counters('business',['vertex_heap','vertex_inline','edge_heap','heap_batch_rows','direct_rows']))}

BN 的顶点回表减少 99.36%，IS3 减少 98.46%。IS3 仍要展开、检查边可见性、排序和传输结果。IS1 只省下 16 次相邻顶点回表，未观察到明确的整体提速。边属性覆盖策略沿用 G7，IS3 的边回表两版均为零。

只有请求的属性全部可用且可见性图（VM）确认了相应页，才使用新内联路径。其余按原有 TID 路径读取可见元组。不完整的 VM 和过长属性都能触发回退。历史 Block 业务图的离线记录显示，9,892 个 Person 均有 XD 引用，X1 属性字节为零。这个分布无法推算逐查询访问了多少 XD 页，也不能把跨库耗时之差当成 PostgreSQL 回表耗时。

### 单独测量 NODE 内联的影响

两边都运行 G8 的 Dense 直达布局。基线 B 省略新增列，G8 指定 ID、名、姓。两边都正常选择读取路径，建库后的三库大小完全相同。该对照包含读取路径变化带来的全部影响。

{latency(['props'],False)}

### 独立复测

在新的实例内重建 G7 和 G8，复测 56 组输入，正式 160 轮。IS3 和 BN 保持改善。IC1 的置信区间落在零以下。复核 8 组 IC1 计划，候选算子的遍历方向、前沿、反向探测边数和命中结果相同，共享缓冲命中计数合计 1,386 → 1,274。现有记录不能确定回退原因。下一步应在相同连接轮换下分开记录候选遍历、属性投影和结果组装的耗时。

{latency(['confirm'],False)}
""".rstrip()

def more():
    return f"""
## 3　两组子图的 G1–G5 遍历

KNOWS 图有 9,892 点、180,623 边。混合图有 35,387 点、449,284 边。两边均沿 KNOWS 展开，混合图保留其他关系以测量布局和类型过滤的影响。G1 至 G4 分别双向遍历 1、2、3、5 跳，G5 沿出边遍历 8 跳。均排除起点、按可达点去重。

### 与历史 Block 返回形式对齐的计数查询

正式 160 轮。PostgreSQL 从 VID 开始，执行 `SELECT count(*) FROM pgadj.bfs(…)`。Neo4j 使用 elementId 找起点，原生 Cypher 变长展开后去重计数。计时前额外核对完整的顶点和距离结果。两边没有业务 ID 到内部 ID 的外部映射开销。

{latency(['rt0','rt1'])}

### 混合图的 Dense 访问

|查询|目录访问，G7 → G8|叶页访问|边可见性检查|
|---|---:|---:|---:|
{lines(counters('rt1',['directories','leaves','edge_vm']))}

G4 的目录与叶页访问合计 13,280 → 4,810，减少 63.78%，仍执行 1,806,085 次边可见性检查。G5 只沿出边，不能充分利用双向共享。它的叶页访问还多了 25 次。减少目录访问没有转化为确定的八跳提速。

### 保留 G7 的原聚合并检查短查询波动

原聚合返回行数、顶点 ID 和距离之和，正式 80 轮。它比单纯计数多了两项聚合，因此没有套用 Block 的计数延时。

{latency(['t0','t1'],False)}

G1 再跑一次单连接 320 轮和一次轮换连接 640 轮。每组轮换 8 对连接，每对另预热 12 轮再跑 80 轮，交替改变建连顺序。

{latency(['check0','check1','multi0','multi1'],False)}

|子图|连接 1|连接 2|连接 3|连接 4|连接 5|连接 6|连接 7|连接 8|
|---|---:|---:|---:|---:|---:|---:|---:|---:|
{sessions('multi0')}
{sessions('multi1')}

两组计数主测和轮换汇总均在 5% 以内。原聚合初测的 KNOWS、320 轮混合图以及个别连接超过该线，不能宣布全部场景达标。下一步先检查一跳固定开销和 G5 的出边定位，再考虑修改页格式。

## 4　实现及验收

以下用法面向全新隔离的 PostgreSQL 18 实验库，假设已按 `tests/g8/bench.py` 创建并装载顶点、边表以及唯一键。使用新扩展 SQL 安装，未提供 G7 在线升级。设置为会话级别，重建时也需显式设置相同 Dense 策略。

```sql
CREATE EXTENSION pgadj;
SET pgadj.enable_vm = on;
SET pgadj.dense_layout = 'direct';
SELECT pgadj.create_graph_index(
  'social', 'vertex', 'edge', 'C32', 1,
  'property_value', 'creationdate', ARRAY['id','firstname','lastname']
);
SELECT pg_relation_size(node), pg_relation_size(rxd), pg_relation_size(dense)
FROM pgadj.registry;
```

默认 `classic` 保留原布局，`paired` 只启用双向合页，`direct` 同时启用合页和单页直达。新增的列清单会写入注册表。点、边的完整属性和行版本保留在 PostgreSQL Heap。三份 Store 仍通过 PostgreSQL 的页、缓冲管理和 WAL 持久化。实验对象是受写保护的冻结图，当前结论不适用于在线增删、并发更新或生产升级。

|新增验收|组数|主要覆盖范围|
|---|---:|---|
|G8-A|3|共享页、方向、自环与平行边、溢出转树、可见元组核对|
|G8-B|3|单向及双向直达、超限回退、类型隔离|
|G8-C|6|短文本、UTF-8、NULL 与超长值、VM 关闭与缺失、重建、崩溃恢复、非法配置|
|跨阶段|2|完整宽键、双游标和事务回滚|

14 个新增组共 28 条记录。G8、G7、G6、G5、G4、G3、G2、VM、F1、F2、F3 共 11 套回归通过。阶段、回归及计时合计 28 次停库校验未发现坏页。离线核验另拒绝了 8 类异常记录，包含 SQL 改动、错误结果、资源配置变化和回表数异常。

## 5　计量口径与复核

- PostgreSQL 18.7，8 KiB 页，shared_buffers 128 MiB，work_mem 8 MiB。CPU 0、1，配额 2 核，内存上限 8 GiB。开启 fsync、整页写、同步提交、数据校验和与 VM，关闭 JIT 和查询内并行。历史 Block 采用相同 CPU 与内存上限，页缓存 128 MiB，JVM 堆 512 MiB。
- SF1 计时实例在磁盘上，每个测试组重建。仅独立的 F3 合成边界验收使用了临时内存表空间。每轮随机排列参数，每相邻两轮反转两版执行次序。客户端从请求到拉完结果计时，不计摘要验证。计时外逐输入重放的执行计划均为 0 个 Shared Read Blocks，这不证明每次计时都没有读盘。
- 每个输入取正式轮次的中位数，再对输入等权平均。95% 区间对相邻两轮整体重采样 4,000 次。区间只反映固定输入下的重复计时波动，不覆盖跨时段或跨连接差异。轮换实验另列每对连接的结果。CSV 的 P95 取全部输入与轮次的混合分布。
- 附件包含按输入的中位数、各轮计时和结果摘要、执行计划、访问计数、物理大小和构建时间。ZIP 中的 `tests/g8/README.md` 说明如何离线核验和重新运行。Markdown 中的结论对应本次归档数据，重新测量须重新解读。
"""
src=out/(name+'.md')
src.write_text((docs()+'\n'+more()).replace('三库','三个 Store '))

s=subprocess.check_output(['pandoc',str(src),'-f','gfm','-t','html5','--no-highlight','--wrap=none']).decode()
s=re.sub('<colgroup>.*?</colgroup>','',s,flags=re.S)
s=s.replace('<table>',"<div class='scroll'><table>").replace('</table>',"</table></div>")
panel='<figure><figcaption>业务图的三个 Store <small>MiB</small></figcaption>'
for key,v in [('G7',36.0859375),('G8-A',29.828125),('G8-B',29.6328125),('G8-C',29.6328125)]:
    panel+=f'<div class="row"><span>{key}</span><div class="track"><div class="bar" style="width:{v/36.0859375*100:.3f}%"></div></div><b>{v:.3f}</b></div>'
s=s.replace('<h2',panel+'</figure><h2',1)
s+='<h2 id="cases">逐项查询与参数</h2><p>选择一组查询可查看每个输入的计时中位数，点击数值列名排序。时间单位为毫秒。</p>'
for m,title in [('business','业务主测'),('rt0','KNOWS 计数'),('rt1','混合图计数'),('props','内联开关对照'),('confirm','独立业务复测')]:
    s+='<h3>'+title+'</h3>'
    for group in [x for x in stats if x['mode']==m]:
        q=group['query']
        rows=[z for z in cases if z['mode']==m and z['query']==q]
        header=['序号',group['base'],'G8','节省 %']+(['Block'] if group['neo_ms'] else [])
        s+=f'<details class="query"><summary>{q}　{len(rows)} 组　·　{pct(group,"saved_pct")}</summary><div class="scroll"><table class="sort"><thead><tr>'
        s+=''.join(f'<th><button>{a} ↕</button></th>' for a in header)+'<th>参数</th></tr></thead><tbody>'
        for z in rows:
            values=[z['case'],ms(z,'base_ms'),ms(z,'g8_ms'),pct(z,'saved_pct')[:-1]]
            if z['neo_ms']:values.append(ms(z,'neo_ms'))
            values.append(html.escape(z['args']))
            s+='<tr>'+''.join('<td>'+a+'</td>' for a in values)+'</tr>'
        s+='</tbody></table></div></details>'
page='''<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj G8 · SF1 索引空间与热查询</title>
<style>
*{box-sizing:border-box}body{margin:0;font:16px/1.78 system-ui,sans-serif;color:#172e40;background:#f4f6f7}main{margin:auto;max-width:1000px;padding:40px 56px 72px;background:#fff;border-top:5px solid #08786c}nav{display:flex;gap:9px;flex-wrap:wrap}nav a{font-size:14px;text-decoration:none;border:1px solid #c1d4d9;padding:4px 12px;border-radius:5px;color:#175452}nav a:hover{background:#eaf6f4}header{font:600 13px system-ui;letter-spacing:.14em;color:#08786c;margin:28px 0 5px}h1{font-size:clamp(23px,3.3vw,33px);margin:10px 0;line-height:1.43}h2{font-size:22px;margin:36px 0 12px;padding-top:16px;border-top:1px solid #d8e1e5}h3{font-size:18px}strong{color:#07685c}small{font-weight:400;color:#516473}p,li{overflow-wrap:anywhere}li{margin:10px 0}ul,ol{padding-left:24px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}td,th{text-align:right;padding:8px 10px;border-bottom:1px solid #dde5e8}td:first-child,th:first-child{text-align:left}th{background:#17384a;color:#fff}tr:nth-child(even){background:#f1f7f8}tr:hover{background:#e5f6ef}pre{padding:18px;overflow:auto;color:#dcf3ed;background:#152f40;border-radius:5px;font:14px/1.55 monospace;white-space:pre-wrap;overflow-wrap:anywhere}summary{cursor:pointer;color:#006c60}figure{font-variant-numeric:tabular-nums;margin:26px 0 0;background:#f4f8f9;padding:18px 22px;border-radius:8px}figcaption{display:flex;justify-content:space-between;font-weight:650;margin-bottom:12px}.row{display:grid;grid-template-columns:88px 1fr 56px;align-items:center;gap:12px;font-size:15px;line-height:2.3}.row b{text-align:right}.track{background:#e2eaed}.bar{background:#66808d;height:14px}.row:nth-child(3) .bar{background:#25829a}.row:nth-child(4) .bar{background:#058372}@media(max-width:680px){main{padding:20px 15px}figure{padding:14px}.row{grid-template-columns:70px 1fr 45px;gap:8px;font-size:14px}nav a{padding:4px 7px}h2{font-size:19px}}@media print{nav{display:none}main{padding:0}.scroll{overflow:visible}table{font-size:11px}figure,tr{break-inside:avoid}}
.query{margin:10px 0;padding:10px 14px;border:1px solid #d9e1e3;border-radius:5px}.query>summary{font-weight:650}button{font:inherit;color:inherit;border:0;cursor:pointer;background:transparent;padding:0}.scroll{margin:10px 0}.row{grid-template-columns:56px 1fr 64px}.row .bar{background:#067766}.row:nth-child(4) .bar{background:#82919e}</style><main><nav>'''
for suffix,title in [('.zip','源码与原始记录'),('-summary.csv','计时汇总'),('-inputs.csv','逐项数据'),('-storage.csv','空间'),('-counters.csv','回表与访问'),('.md','Markdown')]:
    page+=f'<a href="{name+suffix}" download>{title}</a>'
page+='<a href="#cases">逐项查询 ↓</a></nav><header>POSTGRESQL 18　 /　 LDBC SF1　 /　 HOT CACHE</header>'
page+=s+'''</main><script>
document.querySelectorAll("table.sort").forEach(t=>t.querySelectorAll("button").forEach((b,i)=>{
 b.onclick=()=>{const body=t.tBodies[0],dir=b.dataset.dir==='1'?-1:1;
 b.dataset.dir=dir;Array.from(body.rows).sort((a,c)=>dir*(Number(a.cells[i].textContent)-Number(c.cells[i].textContent))).forEach(row=>body.appendChild(row))};
}));</script></html>'''
(out/(name+'.html')).write_text(page)
