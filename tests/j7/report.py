"""Recheck raw SF1 timing evidence, execution plans and both saved baselines."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-J7'
r=Path('results')
def read(path):return json.loads(Path(path).read_text())
s=read(r/'bench.json')
j=read('../j4/results/paired.json')
ref=read('../i/neo-answers.json')
cases=read('../i/cases.json')
plans=json.load(gzip.open(r/'plans.json.gz'))
keys=['IS'+str(i) for i in range(1,8)]+['IC'+str(i) for i in range(1,15)]
titles=['个人资料','最近发布的消息','好友及关系属性','消息内容','消息作者','消息所在论坛','消息回复',
        '限定姓名的朋友','好友的最近消息','两国消息统计','新增话题','论坛发帖数','共同话题','最新点赞',
        '最近回复','两跳内最近消息','兴趣匹配','工作经历','话题类别','最短距离','全部最短路径及权重']
pairs=[(k,i) for k in keys for i in range(5)]
cy={k:Path('../h/queries/'+k+'.cypher').read_text() for k in keys}
def sha(b):return hashlib.sha256(b).hexdigest()
def digest(x):return sha(json.dumps(x,separators=(',',':'),sort_keys=True,ensure_ascii=False).encode())
ans={(k,i):digest(ref[f'{k}-{i}']) for k,i in pairs}
assert len(cy)==21 and len(pairs)==len(plans)==105
assert all(sha(v.encode())==s['query_sha256'][k] for k,v in cy.items())
assert s['settings']['extensions']==['pgadj','plpgsql']
assert all(v==s['settings'][k] for k,v in j['settings'].items())
for f in ('checksums.txt','checksums-accept.txt'):
    assert 'Bad checksums:  0' in (r/f).read_text()
gates=read(r/'gates.json')
assert all(gates[k] for k in 'ABCDEFGH')
assert (s['warm'],s['formal'],len(s['rounds']))==(3,7,10)
def values(run,pos):
    res=defaultdict(list)
    for idx,round_ in enumerate(run['rounds'][:run['warm']+run['formal']]):
        matches=[v for v in round_ if v[0] in keys]
        assert len(matches)==len(pairs) and {(x[0],x[1]) for x in matches}==set(pairs)
        for v in matches:
            k,i=v[:2]
            t=k,i
            assert v[pos]>0 and ans[t]==v[pos+1]
            if run is s:
                plan=plans[f'{k}-{i}']['Plan']
                assert v[4]==plan['Actual Rows']==plan['Results']
                assert plan['Custom Plan Provider']=='GraphExpandPipeline' and not plan.get('Plans')
                assert plan['Vertex heap scans']==0
            if idx>=run['warm']:res[t].append(v[pos]/1e6)
    return res
now=values(s,2)
prior=values(j,4)
block=defaultdict(list)
seen=set()
for x in csv.DictReader(open('../i/results/block.csv')):
    if x['query'] not in keys:continue
    p=x['query'],int(x['case'])
    assert ans[p]==x['hash'] and (p,x['round']) not in seen
    seen.add((p,x['round']))
    block[p].append(int(x['ns'])/1e6)
assert all([len(data[p]) for data in (now,prior,block)]==[7,7,3] for p in pairs)
metrics=['Results','Vertex index seeks','NODE routes','XD routes','Dense routes','Dense leaves','Edges examined',
         'Vertex inline','Vertex heap','Edge inline','Edge heap','BFS starts','BFS reuses','Shortest paths',
         'TopK bypassed projections','Early predicate rejects']
def group(ps):
    x,y,z=[mean(median(data[p]) for p in ps) for data in [now,prior,block]]
    return dict(J7_ms=round(x,6),J4_ms=round(y,6),Block_ms=round(z,6),
                J7_over_J4=round(x/y,5),J7_over_Block=round(x/z,5),
                **{m:sum(plans[f'{k}-{i}']['Plan'][m] for k,i in ps) for m in metrics})
def write(suffix,rows):
    with (out/f'{name}-{suffix}.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
summary={k:group([p for p in pairs if p[0]==k]) for k in keys}
groups={k:group([p for p in pairs if p[0].startswith(k)]) for k in ('IS','IC','I')}
write('summary',[dict(query=('ALL' if k=='I' else k),**v) for k,v in list(summary.items())+list(groups.items())])
write('inputs',[dict(query=k,case=i,params=json.dumps(cases[k][i],ensure_ascii=False),
    **group([(k,i)]),hash=ans[k,i],J7_samples=now[k,i],J4_samples=prior[k,i],
    Block_samples=block[k,i],operators=plans[f'{k}-{i}']['Plan']['Operators']) for k,i in pairs])
wins=[sum(v['J7_ms']<v[x+'_ms'] for v in summary.values()) for x in ['J4','Block']]
slow=sorted(keys,key=lambda k:summary[k]['J7_ms'],reverse=True)
total=groups['I']
for k,v in summary.items():print(k,*(round(v[x+'_ms'],3) for x in ('J7','J4','Block')))
print(wins,groups)
def ms(v):return f"{v:.3f}"
def num(k,x):return f"{summary[k][x]:,}"
def line(k,v):
    return f"| {k} | {ms(v['J7_ms'])} | {ms(v['J4_ms'])} | {ms(v['Block_ms'])} | {v['J7_over_J4']:.2f}× | {v['J7_over_Block']:.2f}× |\n"
md=f"""# pgadj 0.8-J7 · LDBC SNB 21 条只读查询

**IS1–IS7、IC1–IC14 在全量 SF1 上通过。** 21 条原始 Cypher 各 5 组输入，105 份实际执行计划均由 GraphExpandPipeline 执行。三轮预热与七轮正式采样共校验 1,050 次结果，全部与归档 Neo4j 参考答案一致。测试库仅安装 pgadj 和 PostgreSQL 自带的 plpgsql。

**性能仍有明显差距。** 各查询等权，J7 为 {ms(total['J7_ms'])} ms，J4 历史入口为 {ms(total['J4_ms'])} ms，Neo4j Block 历史入口为 {ms(total['Block_ms'])} ms。J7 在 {wins[0]}/21 项上低于 J4，在 {wins[1]}/21 项上低于 Block。最耗时的三项是 {'、'.join(slow[:3])}。下面的比值越小越好，超过 1 表示 J7 用时更多。

## 单客户端端到端热测

| 范围 | J7 ms | J4 ms | Block ms | J7 / J4 | J7 / Block |
|---|---:|---:|---:|---:|---:|
"""
for k,t in [('IS','7 条短查询'),('IC','14 条复杂查询'),('I','全部 21 条')]:md+=line(t,groups[k])
md+="""
| 查询 | J7 ms | J4 ms | Block ms | J7 / J4 | J7 / Block |
|---|---:|---:|---:|---:|---:|
"""
for k,t in zip(keys,titles):md+=line(k+' · '+t,summary[k])
md+=f"""
## 执行证据

- **入口**　通过 pgadj.cypher_native 的六参数重载传入原始查询和两组有类型的名称、值数组。CustomPath 规划一个 GraphExpandPipeline CustomScan，C 执行器每次执行时解析 Cypher、绑定变量槽、选择局部执行策略，再消费有类型的结果。没有把 Cypher 拼成 SQL、调用 SPI 或把查询树转为 JSON。客户端的 Python 和 JSON 文件用于准备输入、保存计划和比对结果。
- **访问**　沿用冻结的点边 heap、NODE、Relationship XD 和 Dense。点属性优先使用内联值，缺失时使用 TID。起点查询可使用键或标签 B-tree。执行器按路径限制同一条边重复使用，支持逆向展开、多种物理类型、OPTIONAL 空行、分组、排序、去重、UNWIND、列表推导与 reduce。
- **计划**　每条查询只有一个 PostgreSQL 自定义扫描节点。内部在 C 中串接多个算子，WITH 和最终投影均可能物化。当前只在扫描内部选择方向、提前过滤与复用 BFS，尚未把每个内部算子单独交给 PostgreSQL 做成本竞争。
- **最短路径**　IC1 共启动 {num('IC1','BFS starts')} 次 BFS，后续目标复用搜索 {num('IC1','BFS reuses')} 次。IC14 在各组最短距离上保留全部前驱，累计还原 {num('IC14','Shortest paths')} 条最短路径。IC14 比较路径顶点序列和权重，仅允许相同权重内改变顺序。

下表为五组独立 EXPLAIN ANALYZE 的计数合计。重复访问同一条边会重复计数。heap 读取可能命中缓存，不能从回表次数直接推算物理 I/O 或耗时。点属性内联按属性读取次数记录，点回表按实际复用槽后触发的 heap fetch 记录，二者不能相除作为命中率。

| 查询 | 结果行 | 展开起点 | 检查边 | 点回表 | 边回表 | TopK 跳过投影 | 提前过滤 |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for k,v in summary.items():
    md+='| '+k+' | '+' | '.join(num(k,m) for m in ['Results','NODE routes','Edges examined','Vertex heap','Edge heap','TopK bypassed projections','Early predicate rejects'])+' |\n'
md+=f"""
## 下一步性能验证

1. IC5 的五组参数触发 {num('IC5','Edge heap')} 次边回表。建议先验证会员关系日期的覆盖率与论坛端反向展开的代价。
2. IC3 提前排除 {num('IC3','Early predicate rejects')} 个候选，IC9 省下 {num('IC9','TopK bypassed projections')} 次完整投影。仍需比较按时间取候选与先展开邻接的成本。
3. IC6、IC10 和 IC14 优先检查重复的相关模式求值、集合探测以及按端点复用结果的可能性。上述方向尚未做单因素归因。

## 验收范围与可比性

- 数据来自 31 个核验过解压哈希的 SF1 文件，3,181,724 个点，17,256,038 条边。三个 Store 分别为 260,661,248、339,951,616 和 471,703,552 字节。相对 J6 新增覆盖全表的 label_id B-tree，大小 {s['settings']['label_index_bytes']:,} 字节。点边 heap 与原生索引均落盘，只有装载临时排序可在共享内存中进行。
- PostgreSQL 18.7，CPU 0、1，2 vCPU 配额、8 GiB 总内存限制，shared_buffers 1 GiB，work_mem 32 MiB，JIT 和并行查询关闭。单客户端，本地 Unix socket。测量从发起 EXECUTE 到解码全部结果，包含本次执行的 C 解析和绑定。计划采集、规范化和摘要校验均在计时之外。
- 各输入取正式轮中位数，每项对 5 个输入等权平均。历史 J4 来自 paired.json 的 J4 一侧，7 轮，旧路径包含 PL/Python、SPI 和 JSONB 输出。历史 Neo4j Community 2026.11.0 Block 来自 block.csv，3 轮，1 GiB 页缓存、1 GiB JVM 最大堆，使用本机 Bolt 显式事务。历史批次混排了 33 项，当前仅混排 21 项。硬件负载、协议、优化器、旧版专用改写与返回格式有差异，不能将全链路之比视为物理索引之比。
- 复用既有规范化规则，含 IS4 的参考列序、IS7 和 IC14 的并列项、IC1 和 IC12 的无序集合。每组均核对完整答案摘要。105 份 EXPLAIN 计划均未出现顶点 heap 全表扫描。另有 {sum(len(x) for x in gates.values())} 项独立小图验收。停库页校验通过。
- 范围限于仓库中 SNB 静态交互读模板，不含更新、并发吞吐或官方认证。要求主库、管理员、冻结图与非 SERIALIZABLE 快照。内存保护可能中断过大的查询，不支持自动溢写。路径实际搜索深度保护为 128，超限报错。当前实现覆盖这里验证的 Cypher 子集。
"""
(out/(name+'.md')).write_text(md)

css='\n*{box-sizing:border-box}html{background:#f7f9fb;color:#182f41;font:16px/1.75 system-ui,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}body{margin:0}main{max-width:1160px;margin:auto;padding:0 36px 64px}\nnav{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:20px 0 37px}a{color:#006961;text-underline-offset:3px}nav a{background:#e4f1f0;border-radius:6px;padding:6px 12px;text-decoration:none;font-size:14px;font-weight:560}nav a:last-child{background:#174464;color:white}nav a:hover{box-shadow:0 0 0 2px #087d72}\n.eyebrow{color:#0b7361;font:bold 13px/1.3 ui-monospace,monospace;letter-spacing:.12em}h1{font-size:clamp(25px,3.6vw,40px);line-height:1.33;letter-spacing:-.03em;margin:14px 0 25px}h2{margin:40px 0 12px;font-size:23px}p,li{max-width:92ch}ul{padding-left:21px}li{margin-bottom:12px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:26px}.metrics div{border:1px solid #d5e2e6;border-top:3px solid #347495;background:white;padding:16px 20px;border-radius:8px;color:#445d70;font-size:14px}.metrics div:first-child{border-top-color:#008775}.metrics div:last-child{border-top-color:#c07122}.metrics b{font-size:clamp(21px,2.6vw,32px);display:block;color:#102f49}.metrics small{font-size:14px}\n.grid{border:1px solid #d4e0e5;border-radius:9px;overflow-x:auto;background:white;margin:16px 0}table{width:100%;font-size:14px;border-collapse:collapse}td,th{padding:10px 12px;text-align:right;white-space:nowrap}td:first-child,th:first-child{position:sticky;left:0;text-align:left;font-weight:650;background:inherit}th{background:#19394d!important;color:white;font-size:13px}tr{background:white}tr:nth-child(even){background:#f2f7fa}tr:hover{background:#e0f1f0}td:nth-child(4){font-weight:600}details{border:1px solid #d7e2e8;border-radius:7px;background:white;padding:9px 15px;margin:7px 0;scroll-margin:15px}summary{font-weight:650;cursor:pointer}summary span{float:right;font:14px/2 ui-monospace,monospace;color:#246470}pre{background:#112e40;color:#e5f4f7;font:13px/1.6 ui-monospace,monospace;white-space:pre-wrap;overflow-wrap:anywhere;padding:18px;border-radius:6px;max-height:480px;overflow:auto}details:target{border-color:#118a7d}\n@media(max-width:750px){main{padding:0 14px 36px}.metrics{grid-template-columns:repeat(2,1fr);gap:8px}.metrics div{padding:10px}.metrics small{font-size:12px}nav{padding-bottom:23px}nav a{font-size:13px;padding:4px 7px}summary span{font-size:12px}td,th{padding:10px 8px}}\n@media print{body{background:white}nav,details{display:none}main{padding:0}.grid{overflow:visible}td,th{padding:5px;font-size:10px}tr,section{break-inside:avoid}}\n'

body=subprocess.run(["pandoc","-f","gfm","-t","html","--wrap=none"],input=md,text=True,
                    capture_output=True,check=True).stdout
body=re.sub(r"<colgroup>.*?</colgroup>","",body,flags=re.S)
body=body.replace("<table>",'<div class="grid"><table>').replace("</table>","</table></div>")
cards='<section class="metrics">'
for caption,num,remark in [('只读模板','21 / 21','7 条短查询 · 14 条复杂查询'),
       ('原生计划','105 / 105','C CustomScan'),
       ('逐次验证','1,050 / 1,050','含 315 次预热'),
       ('热测低于 J4',f'{wins[0]} / 21','逐项等权 · 历史对照')]:
    cards+=f"<div>{caption}<b>{num}</b><small>{remark}</small></div>"
body=body.replace('</h1>','</h1>'+cards+'</section>',1)
nav=''.join(f'<a href="{name}{suffix}">{label}</a>' for label,suffix in [
    ('源码和证据包','.zip'),('逐项 CSV','-summary.csv'),('105 组明细','-inputs.csv'),('Markdown','.md')])
chart='<div class="compare"><label for="mode">逐项耗时比</label><select id="mode"><option>相对 J4 历史</option><option>相对 Block 历史</option></select>'
chart+='<p>按耗时比从大到小排列。中线为 1×，使用对数刻度。向左为 J7 更快，向右为 J7 更慢。点击查询名可查看计划。</p>'
import math
for j,field in enumerate(('J7_over_J4','J7_over_Block')):
    chart+='<section class="series"'+(' hidden' if j else '')+'>'
    scale=max(abs(math.log(v[field])) for v in summary.values())
    for k in sorted(keys,key=lambda k:-summary[k][field]):
        ratio=summary[k][field]
        w=50*abs(math.log(ratio))/scale
        offset=50-w if ratio<1 else 50
        color='#087f73' if ratio<1 else '#b86132'
        chart+=f'<div class="run"><a href="#row-{k}">{k}</a><span><i style="background:{color};left:{offset:.2f}%;width:{w:.2f}%"></i></span><b>{ratio:.3f}×</b></div>'
    chart+='</section>'
body=body.replace('</table></div>','</table></div>'+chart+'</div>',1)
body+='<h2 id="trace">原始查询与实际执行计划</h2><p>每项可展开五组参数。计划在独立校验阶段采集，计时取自正式轮次。</p>'
for k,t in zip(keys,titles):
    body+=f'<details id="row-{k}"><summary>{k} · {t} <span>{ms(summary[k]["J7_ms"])} ms</span></summary>'
    body+='<pre>'+escape(cy[k].strip())+'</pre>'
    for i in range(5):
        p=plans[f'{k}-{i}']['Plan']
        body+=f'<details><summary>第 {i+1} 组 · {p["Results"]} 行 <span>{ms(median(now[k,i]))} ms</span></summary>'
        body+='<pre>'+escape(json.dumps(dict(input=cases[k][i],J7_ms=now[k,i],sha256=ans[k,i],plan=p),
                                         indent=2,ensure_ascii=False))+'</pre></details>'
    body+='</details>'
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj J7 · 21 条只读 Cypher</title><style>"""+css+"""
.compare{border:1px solid #d4e0e5;padding:20px;background:#fff;border-radius:10px}.compare label{font-weight:700}
.compare p{font-size:14px;color:#43586d}.compare select{font:inherit;color:#19475a;padding:5px;margin-left:10px;max-width:94%}
.run{display:grid;grid-template-columns:55px 1fr 82px;align-items:center;font-size:14px;line-height:1.65}
.run b{text-align:right}.run span{position:relative;background:#f5f8fa;height:14px}
.run span:after{content:'';position:absolute;left:50%;height:100%;border-left:1px solid #234}
.run i{position:absolute;height:100%;border-radius:1px;min-width:1px}
@media(max-width:600px){.compare{padding:10px}.compare select{font-size:14px}}
</style><main><nav>"""+nav+'<a href="#trace">执行计划 ↓</a></nav><div class="eyebrow">POSTGRESQL 18.7 &nbsp; / &nbsp; SF1 · STATIC READ</div>'+body+"""</main>
<script>document.querySelector('#mode').addEventListener('change',function(){document.querySelectorAll('.series').forEach((e,i)=>e.hidden=i!==this.selectedIndex)});
document.querySelectorAll('.run a').forEach(a=>a.addEventListener('click',()=>document.getElementById(a.hash.slice(1)).open=true));</script></html>"""
assert page.count('<summary>')==126
(out/(name+'.html')).write_text(page)
