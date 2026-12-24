"""Recheck raw SF1 timing evidence, execution plans and three saved baselines."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-J8'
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
assert len(gates)==16 and sum(map(len,gates.values()))==99 and sum(len(v) for k,v in gates.items() if k>'H')==48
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
baseline=read('../j7/results/bench.json')
assert s['query_sha256']==baseline['query_sha256']
assert all(s['settings'][k]==v for k,v in baseline['settings'].items())
assert all(s['settings'][x]=='on' for x in ('pgadj.enable_trail_batch','pgadj.enable_frontier_paths'))
assert read(r/'storage.json')==read('../j7/results/storage.json')
assert [[v[:2] for v in x] for x in s['rounds']]==[[v[:2] for v in x] for x in baseline['rounds']]
previous=values(baseline,2)
historical=json.load(gzip.open('../j7/results/plans.json.gz'))
prior=values(j,4)
block=defaultdict(list)
seen=set()
for x in csv.DictReader(open('../i/results/block.csv')):
    if x['query'] not in keys:continue
    p=x['query'],int(x['case'])
    assert ans[p]==x['hash'] and (p,x['round']) not in seen
    seen.add((p,x['round']))
    block[p].append(int(x['ns'])/1e6)
assert all([len(data[p]) for data in (now,previous,prior,block)]==[7,7,7,3] for p in pairs)
metrics=['Results','Vertex index seeks','NODE routes','XD routes','Dense routes','Dense leaves','Edges examined',
         'Vertex inline','Vertex heap','Edge inline','Edge heap','BFS starts','BFS reuses','Shortest paths',
         'TopK bypassed projections','Early predicate rejects']
metrics+=['Frontier rows','Sampled sources','Estimated forward edges','Seed heap rows','Seed text rejects',
          'Property range rows','Property matches','Reverse input edges','Reverse anchors','Set probes',
          'Set matches','Budget fallbacks','Ordered stops','Reduced groups','Trail batches']
focus=['IC9','IC6','IC5','IC3']
assert all(plans[f'{k}-{i}']['Plan']['Budget fallbacks']==0 for k in focus for i in range(5))
def group(ps):
    w,x,y,z=[mean(median(data[p]) for p in ps) for data in (now,previous,prior,block)]
    return dict(J8_ms=round(w,6),J7_ms=round(x,6),J4_ms=round(y,6),Block_ms=round(z,6),
                J8_over_J7=round(w/x,6),J8_over_J4=round(w/y,6),J8_over_Block=round(w/z,6),
                **{m:sum(plans[f'{k}-{i}']['Plan'][m] for k,i in ps) for m in metrics})
def write(suffix,rows):
    with (out/f'{name}-{suffix}.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
def sample_ok(v):
    assert v[2]>0 and v[3]==ans[tuple(v[:2])] and v[4]==plans[f'{v[0]}-{v[1]}']['Plan']['Results']
trial=read(r/'paired.json')
assert len(trial)==4
ab={'on':defaultdict(list),'off':defaultdict(list)}
for ix,t in enumerate(trial):
    assert len(t)==20 and {tuple(z['on'][:2]) for z in t}=={p for p in pairs if p[0] in focus}
    for z in t:
        assert z['on'][:2]==z['off'][:2]
        for mode,v in z.items():
            sample_ok(v)
            if ix:ab[mode][tuple(v[:2])].append(v[2]/1e6)
trail=read(r/'trail.json')
assert len(trail)==10
for name_,rows in trail.items():
    assert len(rows)==4
    for v in rows:
        sample_ok(v)
        assert v[0]=='IC5' and v[1]==int(name_.split('-')[0])
def batch(i,b):return median(v[2]/1e6 for v in trail[f'{i}-{b}'])
def ctrl(k,mode):return mean(median(ab[mode][k,i]) for i in range(5))
def old(k,field):return sum(historical[f'{k}-{i}']['Plan'][field] for i in range(5))
summary={k:group([p for p in pairs if p[0]==k]) for k in keys}
groups={k:group([p for p in pairs if p[0].startswith(k)]) for k in ('IS','IC','I')}
target=group([p for p in pairs if p[0] in focus])
groups['priority']=target
rest=group([p for p in pairs if p[0] not in focus])
groups['rest']=rest
write('summary',[dict(query=('ALL' if k=='I' else k),**v) for k,v in list(summary.items())+list(groups.items())])
write('inputs',[dict(query=k,case=i,params=json.dumps(cases[k][i],ensure_ascii=False),**group([(k,i)]),
    hash=ans[k,i],J8_samples=now[k,i],J7_samples=previous[k,i],J4_samples=prior[k,i],Block_samples=block[k,i],
    same_db_on=ab['on'].get((k,i)),same_db_off=ab['off'].get((k,i)),
    operators=plans[f'{k}-{i}']['Plan']['Operators']) for k,i in pairs])
wins=[sum(v['J8_ms']<v[x+'_ms'] for v in summary.values()) for x in ['J7','J4','Block']]
slow=sorted(keys,key=lambda k:summary[k]['J8_ms'],reverse=True)
total=groups['I']
def ms(v):return f"{v:.3f}"
def num(k,x):return f"{summary[k][x]:,}"
def line(k,v):
    return f"| {k} | {ms(v['J8_ms'])} | {ms(v['J7_ms'])} | {ms(v['J4_ms'])} | {ms(v['Block_ms'])} | {v['J8_over_J7']:.3f}× | {v['J8_over_J4']:.3f}× | {v['J8_over_Block']:.3f}× |\n"
for k,v in list(summary.items())+list(groups.items()):print(line(k,v).strip())
print(wins)
head="""| 查询 | J8 ms | J7 ms | J4 ms | Block ms | J8/J7 | J8/J4 | J8/Block |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
props=read(r/'properties.json')
extra=sum(z['bytes'] for z in props.values())
reg=[k for k in keys if summary[k]['J8_over_J7']>1.05]
save=target['J7_ms']-target['J8_ms']
beats5=sum(median(now['IC5',i])<median(prior['IC5',i]) for i in range(5))
wins_per_case={k:[sum(median(now[k,i])<median(b[k,i]) for i in range(5)) for b in (previous,prior,block)] for k in focus}
assert all('Bad checksums:  0' in (r/z).read_text() for z in ['pgxs.log']+[f'recheck-j{i}.log' for i in range(4,8)])
md=f"""# pgadj 0.8-J8 · 图感知选路与 SF1 热测

**21 条只读查询、105 组输入均通过。** 3 轮预热和 7 轮正式热测共校验 1,050 次结果，全部与归档 Neo4j 参考答案一致。105 份执行计划均使用 GraphExpandPipeline，未发现顶点 heap 全表扫描。

**等权平均时延从 J7 的 {ms(total['J7_ms'])} ms 降到 J8 的 {ms(total['J8_ms'])} ms，降低 {100*(1-total['J8_over_J7']):.1f}%。** 优先优化的四项平均减少 {ms(save)} ms。另 17 项从 {ms(rest['J7_ms'])} ms 变为 {ms(rest['J8_ms'])} ms。J8 在 {wins[0]}、{wins[1]}、{wins[2]} 项上分别快于历史 J7、J4、Neo4j Block。耗时比小于 1 表示 J8 更快。

## 全部查询与重点项

"""+head
for k,t in [('IS','7 条短查询'),('IC','14 条复杂查询'),('I','全部 21 条'),('priority','优先四项'),('rest','其余 17 项')]:md+=line(t,groups[k])
md+='\n'+head+''.join(line(k+' '+titles[i],summary[k]) for i,k in enumerate(keys))
md+=f"""
## 如何解读结果

- J8 仍最耗时的三项为 {'、'.join(slow[:3])}。较历史 J7 耗时增加超过 5% 的查询为 {'、'.join(reg) or '无'}。这是按观测值标出的复测候选，未做显著性检验。对亚毫秒短查询也应关注绝对差值。
- 物理图索引布局未改动。为了复用 J4 的选择性属性访问，J8 相比 J7 增加两个磁盘上的部分 B-tree，合计 {extra:,} 字节（{extra/2**20:.2f} MiB）。消息索引以时间降序、业务 ID 升序排列，成员边索引只有加入时间。两个索引均未索引边端点。IC5 的范围扫描直接从边 heap 读出符合条件的关系，后续路径仍从图索引展开。
- J7、J4 和 Block 复用历史记录。下面的开关对照在 J8 同库完成，适合判断新策略是否有收益。四版端到端差值还包含属性索引配置、客户端、执行器等因素，不能单独用来判断物理图索引快慢。

## 四项重点查询的逐组稳定性

| 查询 | 快于 J7 | 快于 J4 | 快于 Block | J8 最短组 ms | J8 最长组 ms |
|---|---:|---:|---:|---:|---:|
"""
for k in focus:
    ts=[median(now[k,i]) for i in range(5)]
    md+='| '+k+' | '+' | '.join(str(x)+'/5' for x in wins_per_case[k])+f' | {min(ts):.3f} | {max(ts):.3f} |\n'
md+=f"""
IC5 有 {beats5}/5 组快于历史 J4。第 3 组节省 {median(prior['IC5',2])-median(now['IC5',2]):.3f} ms，第 5 组多用 {median(now['IC5',4])-median(prior['IC5',4]):.3f} ms。均值掩盖了不同时间区间的差别。建议继续比较大范围下的边属性筛选和邻接展开成本，并单独跟踪三个较慢参数组。

## 同一实例开关对照

仅切换 pgadj.enable_frontier_paths，保留两条属性索引和相同的 J8 二进制。每个输入先预热一对，再交替执行三对，逐次核对答案。时间为 5 组配对中位数的均值，与整套混排分开计算。

| 查询 | 关闭 ms | 开启 ms | 加速倍数 | 开启后更快的参数组 |
|---|---:|---:|---:|---:|
"""
for k in focus:
    off,on=ctrl(k,'off'),ctrl(k,'on')
    faster=sum(median(ab['off'][k,i])>median(ab['on'][k,i]) for i in range(5))
    md+=f'| {k} | {ms(off)} | {ms(on)} | {off/on:.2f}× | {faster}/5 |\n'
    print('ab',k,ms(off),ms(on),faster)
md+="""
## 执行路径与实际工作量

下表为每项五份独立 EXPLAIN ANALYZE 计划的累计计数。起点 heap 行包含按标签扫描和键查找。点回表记录访问完起点后按 TID 获取属性的次数及有序属性候选。边回表含范围扫描，不能和范围行数相加。命中缓存的 heap 访问也计数。反向展开直接探测原生邻接，前向估算来自至多 8 个起点的实际度数。

| 查询 | J7 检查边 | J8 检查边 | J8 起点 heap 行 | J8 点回表 | J7 边回表 | J8 边回表 | 属性范围行 | 反向首段边 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
"""
for k in focus:
    v=summary[k]
    md+=f"| {k} | {old(k,'Edges examined'):,} | {v['Edges examined']:,} | {v['Seed heap rows']:,} | {v['Vertex heap']:,} | {old(k,'Edge heap'):,} | {v['Edge heap']:,} | {v['Property range rows']:,} | {v['Reverse input edges']:,} |\n"
md+=f"""
1. **IC9**　按时间条件有序读取候选，反向展开检查好友集合。五组共读 {num('IC9','Property range rows')} 条，严格越过第 K 个主排序键才停止。并列时按完整排序键比较。
2. **IC6**　从第二个模式的绑定键反向展开，检查首段候选集合，保留同一 MATCH 的边唯一性和输入重复次数。标签扫描时按文本常量提前排除 {num('IC6','Seed text rejects')} 行。
3. **IC5**　从有界边属性范围构建候选，再以通用的多段游标计算可选路径计数，为 {num('IC5','Reduced groups')} 个分组保留零匹配语义。优先比较排序键，延后非必要投影。
4. **IC3**　对已绑定的 IN 列表去重，从小集合反向展开，先检查中间顶点时间，再与起点集合匹配。全部原始谓词仍会复核。

### IC5 分组路径的批量访问

同库单独切换 pgadj.enable_trail_batch，每组预热一对、正式四对。仅在前缀边类型与后续路径不重合时，才按中间 VID 分批排序。重合时保留逐边 EID 检查。批处理可能增加排序开销。

| 参数组 | 逐组游标 ms | 批量游标 ms | 正式混排 J8 ms | 正式混排 J7 ms | 历史 J4 ms | 范围行 | 批数 |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for i in range(5):
    v=plans[f'IC5-{i}']['Plan']
    md+=f"| {i+1} | {batch(i,0):.3f} | {batch(i,1):.3f} | {median(now['IC5',i]):.3f} | {median(previous['IC5',i]):.3f} | {median(prior['IC5',i]):.3f} | {v['Property range rows']:,} | {v['Trail batches']} |\n"
bt=[mean(batch(i,b) for i in range(5)) for b in range(2)]
print('batch',bt)
md+=f"""
五组均值为逐组 {bt[0]:.3f} ms、批量 {bt[1]:.3f} ms。不同密度和缓存局部性会改变收益。

## 后续优化顺序

1. IC14、IC10、IC12 合计占 21 项等权时延的 {sum(summary[k]['J8_ms'] for k in ['IC14','IC10','IC12'])/total['J8_ms']/21*100:.1f}%。分别检查最短路径的重复交互计数、兴趣集合匹配和标签层级反向展开。
2. IC11 和 IC13 仍落后 J4，后续对照属性优先与双向 BFS。IC4 五组输入均比历史 J7 慢，需在同一环境复测。历史结果无法单独区分噪声和回退。
3. 当前最多抽取 8 个起点，用观察到的度数估计前向边数。后续应校准偏斜分布下的误差，比较多条候选路径的总成本，并让 PostgreSQL 规划器看到更细的基数估计。

## 验收、版本与限制

- 本次运行 PostgreSQL 18.7，2 vCPU，8 GiB 内存上限，shared_buffers 1 GiB，work_mem 32 MiB，关闭 JIT 和并行查询。盘上 3,181,724 个点和 17,256,038 条边。31 个源文件校验通过，三个 Store 字节数与 J7 一致。正式查询无临时表空间重定向。
- J8 与 J7 的模板哈希、输入顺序、预热和正式轮数一致。每组取正式轮中位数，各组和各查询等权。计时从发起 EXECUTE 到收到并解码全部结果，包含 C 解析、绑定、选路和执行。EXPLAIN、规范化与结果校验不计时。J4 历史批次 7 轮，Neo4j Community 2026.11.0 Block 历史批次 3 轮，二者混排 33 项。Block 使用本机 Bolt、1 GiB 页缓存和 1 GiB 最大堆。两库协议和服务端实现不同。
- 沿用 IS4 列顺序、IS7 与 IC14 并列项、IC1 与 IC12 无序集合等归一规则。保留 51 项既有验收，新增 48 项，停库数据页校验通过。另用 PGXS 独立构建并复测，J4 的 165 组编译对照及 J5、J6、J7 的既有验收通过。
- 纯 C 入口为 pgadj.cypher_native 的六参数重载。执行策略由 GraphExpandPipeline 内部在 WITH 边界根据实际输入选择，外层 PostgreSQL 仍只看到一个 CustomScan。尚无独立的多路径全局成本竞争，预算耗尽会丢弃试探结果并走原始路径。仍要求管理员、冻结图、主库与非 SERIALIZABLE 快照。覆盖 SF1 静态读子集，不含并发吞吐、更新和官方认证。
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
       ('热测低于 J7',f'{wins[0]} / 21','逐项等权 · 历史对照')]:
    cards+=f"<div>{caption}<b>{num}</b><small>{remark}</small></div>"
body=body.replace('</h1>','</h1>'+cards+'</section>',1)
nav=''.join(f'<a href="{name}{suffix}">{label}</a>' for label,suffix in [
    ('源码和证据包','.zip'),('逐项 CSV','-summary.csv'),('105 组明细','-inputs.csv'),('Markdown','.md')])
chart='<div class="compare"><label for="mode">逐项耗时比</label><select id="mode"><option>相对 J7 历史</option><option>相对 J4 历史</option><option>相对 Block 历史</option></select>'
chart+='<p>按耗时比从大到小排列。中线为 1×，使用对数刻度。向左为 J8 更快，向右为 J8 更慢。点击查询名可查看计划。</p>'
import math
for j,field in enumerate(('J8_over_J7','J8_over_J4','J8_over_Block')):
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
    body+=f'<details id="row-{k}"><summary>{k} · {t} <span>{ms(summary[k]["J8_ms"])} ms</span></summary>'
    body+='<pre>'+escape(cy[k].strip())+'</pre>'
    for i in range(5):
        p=plans[f'{k}-{i}']['Plan']
        body+=f'<details><summary>第 {i+1} 组 · {p["Results"]} 行 <span>{ms(median(now[k,i]))} ms</span></summary>'
        body+='<pre>'+escape(json.dumps(dict(input=cases[k][i],J8_ms=now[k,i],J7_ms=previous[k,i],J4_ms=prior[k,i],Block_ms=block[k,i],sha256=ans[k,i],plan=p),
                                         indent=2,ensure_ascii=False))+'</pre></details>'
    body+='</details>'
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj J8 · 21 条只读 Cypher</title><style>"""+css+"""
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
