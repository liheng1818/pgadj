"""Verify all timed runs before writing the reader's report and tables."""
from collections import defaultdict
from statistics import mean,median
from html import escape
from pathlib import Path
import csv, gzip, hashlib, json, re, subprocess, sys
assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
base="pgadj-J6"
src=Path('results')
old=Path('../i')
keys=['IS3']+['G'+str(i) for i in range(1,9)]
title=['好友及属性','1 跳双向','1–2 跳双向','1–3 跳双向','1–5 跳双向','1–8 跳出向',
       '入向邻居','双向邻居','评论作者']
inputs=[(k,i) for k in keys for i in range(5)]
def read(p):return json.loads(p.read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
def get(x):return read(src/(x+'.json'))
def avg(v):return mean(v)
def nodes(t):
    yield t
    for n in t.get('Plans',[]):yield from nodes(n)
def total(rows,k):return sum(t[k] for t in rows)
def write(suffix,rows):
    with (out/(base+'-'+suffix+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
def dec(x):return round(x,6)
def reduction(a,b):return 100*(1-a/b)

cases=read(old/'cases.json')
ref=read(old/'neo-answers.json')
cy={k:(old/'../h/queries'/(k+'.cypher')).read_text() for k in keys}
expected={(k,i):sha(json.dumps(ref[f'{k}-{i}'],sort_keys=True,separators=(',',':'),
                  ensure_ascii=False).encode()) for k,i in inputs}
a=get('j6-hot')
init=get('initial')
repeat=get('j6-repeat')
hist=read(Path('../j4/results/paired.json'))
assert a['settings']==hist['settings']==repeat['settings']==init['settings']
assert get('storage')==read(Path('../j4/results/storage.json'))
assert a['cpus']==[0,1] and a['sources']==init['sources']
for file,h in a['sources'].items():assert sha((old/file).read_bytes())==h
assert get('block-provenance')['results/cases.json']==a['sources']['cases.json']
assert all('Bad checksums:  0' in p.read_text() for p in src.glob('checksums*.txt'))
assert len(list(src.glob('recheck-*.log')))==5
assert all('Bad checksums:  0' in p.read_text() for p in src.glob('recheck-*.log'))
gates={k:len(v) for k,v in get('native').items()}
depth=get('j6-depth')
assert len(depth)==120
for k,hops in zip(keys[1:5],[1,2,3,5]):
    for i,q in enumerate(cases[k]):assert depth[f"BOTH-{q['u']}-{hops}"]==ref[f'{k}-{i}']
plans=json.load(gzip.open(src/'j6-plans.json.gz'))
scans={}
for k,i in inputs:
    tree=plans[f'{k}-{i}']['Plan']
    rows=list(nodes(tree))
    scan,=[r for r in rows if r.get("Custom Plan Provider")=='GraphExpand']
    assert scan['Actual Loops']==scan['Seed scans']==1
    assert not any(r['Node Type']=='Function Scan' or r.get('Relation Name')=='e' for r in rows)
    if k in keys[1:6]:
        assert scan['Traversal']=='Distinct BFS' and scan['Unique seed'] and scan['Edge heap']==scan['Vertex heap']==0
        assert all(z['Node Type']!='Sort' for z in rows)
    scans[k,i]=scan
assert len(plans)==len(scans)==45
def series(run,pos):
    data=defaultdict(list)
    warm,n=run['warm'],run['formal']
    assert len(run['rounds'])==warm+n+run.get('uncached',0)
    for j,round_ in enumerate(run['rounds']):
        block=[r for r in round_ if r[0] in keys]
        assert len(block)==45 and {(r[0],r[1]) for r in block}==set(inputs)
        for r in block:
            t=r[0],r[1]
            assert r[-1]==expected[t] and r[pos]>0
            if warm<=j<warm+n:data[t].append(r[pos]/1e6)
    assert all(len(v)==n for v in data.values())
    return data
def block(p):
    data=defaultdict(dict)
    for r in csv.DictReader(p.open()):
        if r['query'] not in keys:continue
        t=r['query'],int(r['case'])
        assert r['hash']==expected[t] and r['round'] not in data[t] and int(r['ns'])>0
        data[t][r['round']]=int(r['ns'])/1e6
    assert set(data)==set(inputs) and all(len(z)==3 for z in data.values())
    return {t:list(z.values()) for t,z in data.items()}

samples={'J6':series(a,3),'J4':series(hist,4),'Block':block(old/'results/block.csv'),
         'typed':series(a,4),'reparse':series(a,5),'initial':series(init,3),
         'repeat':series(repeat,3),'legacy_repeat':series(repeat,4),'Block_repeat':block(src/'block-repeat.csv')}
metrics=['NODE routes','XD routes','Dense routes','Dense leaves','Arcs examined','Packed keys',
         'Adjacency batches','Vertex inline','Vertex heap','Edge inline','Edge heap','Rows emitted']
def result(ts):
    z={name:avg(median(v[t]) for t in ts) for name,v in samples.items()}
    return {**{k+'_ms':dec(v) for k,v in z.items()},
            'reduction_vs_J4_pct':dec(reduction(z['J6'],z['J4'])),
            'J4_over_J6':dec(z['J4']/z['J6']),'Block_over_J6':dec(z['Block']/z['J6']),
            'typed_over_J6':dec(z['typed']/z['J6']),
            'paired_wins':sum(x<y for t in ts for x,y in zip(samples['repeat'][t],samples['legacy_repeat'][t])),
            'paired_n':21*len(ts),
            **{key:sum(scans[t][key] for t in ts) for key in metrics}}
perinput=[dict(query=k,case=i,params=json.dumps(cases[k][i],separators=(',',':')),
               **result([(k,i)]),digest=expected[k,i],
               **{n+'_samples_ms':json.dumps([v for v in d[k,i]]) for n,d in samples.items()}) for k,i in inputs]
table={k:result([t for t in inputs if t[0]==k]) for k in keys}
all_=result(inputs)
write('summary',[dict(query=k,**v) for k,v in table.items()]+[dict(query='ALL',**all_)])
write('inputs',perinput)
for k,z in list(table.items())+[('ALL',all_)]:
    print(k,' '.join(f'{z[name+"_ms"]:.3f}' for name in samples),z['paired_wins'])
print(all_)

assert all(v['J6_ms']<min(v['J4_ms'],v['Block_ms'],v['typed_ms']) and
           v['repeat_ms']<v['legacy_repeat_ms'] for v in table.values())
deep=result([t for t in inputs if t[0] in ('G3','G4','G5')])
assert all_['Vertex inline']==4749 and all_['Vertex heap']==4 and all_['Edge inline']==354
assert sum(gates.values())==141
def stat(z,k):return z[k+'_ms']
md=f"""# pgadj 0.8-J6 · 通用 GraphExpand 的 SF1 热测

**九项端到端时延均低于 J4。** 每项等权汇总，J6 预编译为 **{all_['J6_ms']:.3f} ms**，J4 历史入口为 **{all_['J4_ms']:.3f} ms**，时延降低 **{all_['reduction_vs_J4_pct']:.1f}%**。每次重新解析查询的 J6 为 **{all_['reparse_ms']:.3f} ms**。表中单位均为毫秒，越小越好。

**同场复测也支持这个方向。** 保留 J4 查询引擎，改用同样返回类型化行的接口，在同一个 PostgreSQL 实例交错运行。复测中 J6 和旧接口分别为 {all_['repeat_ms']:.3f} 和 {all_['legacy_repeat_ms']:.3f} ms，945 对中 J6 快 {all_['paired_wins']} 对。G5 的均值从主测 {table['G5']['J6_ms']:.3f} 波动至复测 {table['G5']['repeat_ms']:.3f} ms，报告保留了全部慢样本。

## 九项查询

| 查询 | 含义 | J6 预编译 | J6 每次解析 | J4 历史 | 降幅对 J4 | Block 历史 | Block / J6 |
|---|---|---:|---:|---:|---:|---:|---:|
"""
for k,t in list(zip(keys,title))+[('总体','九项等权')]:
    v=table.get(k,all_)
    md+=f"| {k} | {t} | {v['J6_ms']:.3f} | {v['reparse_ms']:.3f} | {v['J4_ms']:.3f} | {v['reduction_vs_J4_pct']:.1f}% | {v['Block_ms']:.3f} | {v['Block_over_J6']:.2f}× |\n"
md+=f"""
**跨库对照的边界。** Neo4j Block 复用主测和独立复测，九项均值分别为 {all_['Block_ms']:.3f} 和 {all_['Block_repeat_ms']:.3f} ms。历史主测耗时是本次 J6 的 {all_['Block_over_J6']:.2f} 倍。Block 通过本机 Bolt、显式事务及提交执行，J6 使用 Unix socket、自动提交。采集批次、客户端、编译缓存、样本数和查询混排范围不同。这个比例包含上述差异，不能据此声称底层索引快了 {all_['Block_over_J6']:.2f} 倍。IS3 是 LDBC SNB 静态短查询，G1–G8 是仓库的图遍历专项。

## 同场交错测试

两边使用同一图、同一会话与类型化结果。旧路径为 J4 的 pgadj.cypher_rows，保留原来的 PL/Python、JSONB 参数、SPI 和规划规则。新路径为 pgadj.cypher_native，接受文本常量和 bigint 参数。每条查询的参数输入相同。主测随机化三种路径的先后，复测只跑两种类型化接口，每轮交替先后。每项复测共 5 × 21 对。

| 查询 | J6 主测 | 旧类型化主测 | J6 复测 | 旧类型化复测 | 复测降幅 | J6 更快 | Block 独立复测 |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for k,v in list(table.items())+[('总体',all_)]:
    md+=f"| {k} | {v['J6_ms']:.3f} | {v['typed_ms']:.3f} | {v['repeat_ms']:.3f} | {v['legacy_repeat_ms']:.3f} | {reduction(v['repeat_ms'],v['legacy_repeat_ms']):.1f}% | {v['paired_wins']}/{v['paired_n']} | {v['Block_repeat_ms']:.3f} |\n"
md+=f"""
## 遍历为什么变快

1. **一次绑定，一次图扫描。** AGE 派生的 C 解析器生成 AST。pgadj 绑定图、标签、方向、属性和长度，生成 PostgreSQL Query。参数化 CustomPath 接收起点 VID，CustomScan 直接读取 NODE、Relationship XD 和 Dense。45 个实测计划各含一个 GraphExpand。外层 Nested Loop 把起点传给扫描，整条路径没有逐跳边表 JOIN。起点由 PostgreSQL 的 vertex_lookup 属性索引定位。
2. **按语义决定是否去重。** 普通路径逐层保存游标，按当前路径上的 EID 拒绝同边复用，保留平行边、合法回环和重复终点。对于单类型、1..N、排除起点且只统计不同终点的情形，最短可达路径已经满足边不重复，允许用分层 BFS 和已访问位图。精确下界大于 1 或要返回路径长度时保留路径枚举。两跳没有独立算子。
3. **减少重复解码和排序。** 初版 G3–G5 平均 {deep['initial_ms']:.3f} ms，最终 {deep['J6_ms']:.3f} ms。最终版按邻接片段读取紧凑键，通过可见性映射逐边检查，必要时回退到 heap。只有 PostgreSQL 有效、即时生效的整型唯一索引足以证明起点至多一行，且 BFS 已做去重时，才取消外层重复排序。非唯一键仍在所有起点之间做全局去重。两项改动一起验证，初版和最终版分批采样，无法把收益单独分摊给任一改动。

## 实际访问和属性读取

以下为每个查询五组输入在独立 EXPLAIN ANALYZE 中的合计。NODE、XD 和 Dense 表示扩展起点的路由次数，可能重叠。Dense 路由存在不代表所选类型一定读取叶页。邻接记录按访问次数统计。计数只覆盖 GraphExpand 内部，不含起点查找。读取 heap 时数据可能命中共享缓冲区。

| 查询 | NODE | XD | Dense | Dense 叶 | 邻接记录 | 紧凑键 | 点内联 | 点回表 | 边内联 | 边回表 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
"""
for k,v in table.items():
    md+='| '+k+' | '+' | '.join(f'{v[m]:,}' for m in metrics[:6]+metrics[7:11])+' |\n'
md+=f"""
- IS3 共返回 354 条好友记录，353 条直接从 NODE 获取所需点属性，1 条使用 TID 回表。354 次边属性读取都命中内联值。
- G1–G5 共检查 {all_['Packed keys']:,} 个紧凑键，无边 heap 回退。G6–G8 查询外部 ID，共 3 次顶点属性回表。这些计数说明了命中情况，未单独测量一次回表的耗时。
- G4 仍是九项中最慢的一项。五组输入共检查 {table['G4']['Arcs examined']:,} 条邻接记录。后续可在保持语义的前提下，按类型和方向改进基数估计，分别测量前沿排序、NODE 定位和边可见性检查的耗时。

## 验收与测试条件

| 阶段 | 新增检查 | 结论 |
|---|---:|---|
| J6-A | {gates['A']} | 纯核心安装、预编译参数、匿名起点、重扫、CTE、LIMIT |
| J6-B | {gates['B']} | 固定与有界变长、混合方向、平行边、自环、EID、深度上限 |
| J6-C | {gates['C']} | 三个 Store、属性内联与回退、唯一性证明、VM 开关对照 |
| J6-D | {gates['D']} | 非法绑定、边界、过期计划、冻结保护、物理文件和回滚 |
| J6-E | 45 组 | 全部输入摘要匹配 Neo4j，逐计划检查单个 GraphExpand |
| J6-F | 945 次 | 三路径主测，三轮预热、七轮计时，逐次核对答案 |
| J6-G | 945 对 | 同场复测，四轮预热、二十一轮计时，交替先后 |
| J6-H | 120 组 | 从边表独立生成邻接集合，验证五个起点 × 三个方向 × 连续 1–8 跳 |

- **数据**　31 个 SF1 文件按解压后的 SHA-256 核验。3,181,724 个点和 17,256,038 条边存入两个 PostgreSQL heap，三类原生 Store 与 heap 均落盘。索引采用 C32、direct、NODE 内联 id / fn / ln、KNOWS 内联 ts。三个 Store 分别为 260,661,248、339,951,616、471,703,552 字节，和 J4 相同。装载临时排序可用共享内存，查询使用磁盘临时空间。停库检查 401,361 个块，坏页为零。
- **资源**　PostgreSQL 18.7，CPU 0 和 1，2 vCPU 配额，8 GiB 内存上限，shared_buffers 1 GiB，work_mem 32 MiB，JIT 和并行查询关闭，fsync 开启。Neo4j Community 2026.11.0，Block，归档配置为相同 CPU 和内存上限、1 GiB 页缓存和 1 GiB JVM 最大堆。
- **统计**　单客户端静态热读。按每组参数的多轮中位数汇总，五组等权形成单项时延，九项再等权。客户端发起请求至收齐并解码全部结果，校验和 EXPLAIN 在计时之外。IS3 比较有序四列，G1–G5 比较计数，G6–G8 排序后连同重复项比较。未计入冷读、写入、并发吞吐或完整 LDBC 审计。
- **复用**　J4 使用 eee7ccc 的 paired.json 第 4–10 轮 J4 一侧，原接口 pgadj.cypher 返回 JSONB。Block 两批各三轮，核对历史模板、参数、每次答案摘要。九项从旧版 33 项混排中提取。本次仅重新计时 J6 和同场旧类型化路径。J5 单点 52 项、J4 的 165 组编译对照、旧解析和遍历回归均通过。
- **范围**　当前核心路径要求管理员、已冻结图、主库非 SERIALIZABLE 的 MVCC 快照、单起点键等值查找、已登记的边类型和有限路径。支持 1–64 跳固定链或一个有界变长段。本轮独立深度对照到 8 跳。完整 Cypher、动态写入、任意组合的变长段和一般路径上的爆炸式枚举仍需后续工作。
"""
(out/(base+'.md')).write_text(md)

css='\n*{box-sizing:border-box}html{background:#f7f9fb;color:#182f41;font:16px/1.75 system-ui,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}body{margin:0}main{max-width:1160px;margin:auto;padding:0 36px 64px}\nnav{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:20px 0 37px}a{color:#006961;text-underline-offset:3px}nav a{background:#e4f1f0;border-radius:6px;padding:6px 12px;text-decoration:none;font-size:14px;font-weight:560}nav a:last-child{background:#174464;color:white}nav a:hover{box-shadow:0 0 0 2px #087d72}\n.eyebrow{color:#0b7361;font:bold 13px/1.3 ui-monospace,monospace;letter-spacing:.12em}h1{font-size:clamp(25px,3.6vw,40px);line-height:1.33;letter-spacing:-.03em;margin:14px 0 25px}h2{margin:40px 0 12px;font-size:23px}p,li{max-width:92ch}ul{padding-left:21px}li{margin-bottom:12px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:26px}.metrics div{border:1px solid #d5e2e6;border-top:3px solid #347495;background:white;padding:16px 20px;border-radius:8px;color:#445d70;font-size:14px}.metrics div:first-child{border-top-color:#008775}.metrics div:last-child{border-top-color:#c07122}.metrics b{font-size:clamp(21px,2.6vw,32px);display:block;color:#102f49}.metrics small{font-size:14px}\n.grid{border:1px solid #d4e0e5;border-radius:9px;overflow-x:auto;background:white;margin:16px 0}table{width:100%;font-size:14px;border-collapse:collapse}td,th{padding:10px 12px;text-align:right;white-space:nowrap}td:first-child,th:first-child{position:sticky;left:0;text-align:left;font-weight:650;background:inherit}th{background:#19394d!important;color:white;font-size:13px}tr{background:white}tr:nth-child(even){background:#f2f7fa}tr:hover{background:#e0f1f0}td:nth-child(4){font-weight:600}details{border:1px solid #d7e2e8;border-radius:7px;background:white;padding:9px 15px;margin:7px 0;scroll-margin:15px}summary{font-weight:650;cursor:pointer}summary span{float:right;font:14px/2 ui-monospace,monospace;color:#246470}pre{background:#112e40;color:#e5f4f7;font:13px/1.6 ui-monospace,monospace;white-space:pre-wrap;overflow-wrap:anywhere;padding:18px;border-radius:6px;max-height:480px;overflow:auto}details:target{border-color:#118a7d}\n@media(max-width:750px){main{padding:0 14px 36px}.metrics{grid-template-columns:repeat(2,1fr);gap:8px}.metrics div{padding:10px}.metrics small{font-size:12px}nav{padding-bottom:23px}nav a{font-size:13px;padding:4px 7px}summary span{font-size:12px}td,th{padding:10px 8px}}\n@media print{body{background:white}nav,details{display:none}main{padding:0}.grid{overflow:visible}td,th{padding:5px;font-size:10px}tr,section{break-inside:avoid}}\n'

body=subprocess.run(["pandoc","-f","gfm","-t","html","--wrap=none"],input=md,text=True,
                    capture_output=True,check=True).stdout
body=re.sub(r"<colgroup>.*?</colgroup>","",body,flags=re.S)
body=body.replace("<table>",'<div class="grid"><table>').replace("</table>","</table></div>")
cards='<section class="metrics">'
for caption,num,remark in [('九项平均时延',f"{all_['J6_ms']:.3f} ms","J6 · 预编译热读"),
      ('相对 J4 历史',f"−{all_['reduction_vs_J4_pct']:.1f}%","按输入中位数等权"),
      ('同场复测更快',f"{all_['paired_wins']} / 945","对照旧类型化接口"),
      ('单算子计划','45 / 45','逐输入核验实际计划')]:
    cards+=f"<div>{caption}<b>{num}</b><small>{remark}</small></div>"
body=body.replace('</h1>','</h1>'+cards+'</section>',1)
nav=''.join(f'<a href="{base}{suffix}">{label}</a>' for label,suffix in [
    ('源码和证据包','.zip'),('逐项 CSV','-summary.csv'),('45 组明细','-inputs.csv'),('Markdown','.md')])
chart='<div class="compare"><label for="mode">时延对照</label><select id="mode">'
modes=[('主测 · J6 / J4 / Block',[('J6','J6'),('J4','J4'),('Block','Block')]),
       ('同场 · 类型化接口复测',[('repeat','J6'),('legacy_repeat','旧版')]),
       ('J6 · 计划复用与每次解析',[('J6','预编译'),('reparse','重解析')])]
for j,(name,_) in enumerate(modes):chart+=f'<option value="{j}">{name}</option>'
chart+='</select><p>每项单独设定横轴，最长条代表该项用时最多的路径。单位为 ms。</p>'
for j,(_,series_) in enumerate(modes):
    chart+='<section class="series"'+(' hidden' if j else '')+'>'
    for k,t in zip(keys,title):
        v=table[k]
        m=max(v[x+'_ms'] for x,_ in series_)
        chart+=f'<div class="strip"><a href="#row-{k}"><b>{k}</b> · {t}</a><div>'
        for colour,(x,desc) in zip(('#087f73','#416891','#b37629'),series_):
            d=v[x+'_ms']
            chart+=f'<div class="run"><span>{desc}</span><i style="background:{colour};width:{100*d/m:.3f}%"></i><b>{d:.3f}</b></div>'
        chart+='</div></div>'
    chart+='</section>'
body=body.replace('</table></div>','</table></div>'+chart+'</div>',1)
body+='<h2 id="trace">查询、参数与实际执行计划</h2><p>展开任一查询可查看五组参数。时延取自正式轮次，执行计划在计时结束后采集。</p>'
for k,t in zip(keys,title):
    body+=f'<details id="row-{k}"><summary>{k} · {t} <span>{table[k]["J6_ms"]:.3f} ms</span></summary>'
    body+='<pre>'+escape(cy[k].strip())+'</pre>'
    for i in range(5):
        p=plans[f'{k}-{i}']['Plan']
        row=next(r for r in perinput if r['query']==k and r['case']==i)
        arg=next(iter(cases[k][i].values()))
        body+=f'<details><summary>第 {i+1} 组 · ID {arg} <span>{row["J6_ms"]:.3f} ms</span></summary>'
        body+='<pre>'+escape(json.dumps(p,indent=2,ensure_ascii=False))+'</pre></details>'
    body+='</details>'
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj 0.8-J6 · GraphExpand 热测</title><style>"""+css+"""
.compare{border:1px solid #d4e0e5;padding:20px;background:#fff;border-radius:10px}.compare label{font-weight:700}
.compare p{font-size:14px;color:#43586d}.compare select{font:inherit;color:#19475a;padding:5px;margin-left:10px;max-width:94%}
.strip{display:grid;grid-template-columns:180px 1fr;align-items:center;gap:8px;padding:11px 0;border-top:1px solid #dce7ee}
.strip a{font-size:15px;text-decoration:none}.strip a:hover{text-decoration:underline}
.run{display:grid;grid-template-columns:60px 1fr 62px;align-items:center;font-size:13px;line-height:1.5}
.run b{text-align:right}.run i{display:block;height:9px;border-radius:1px;min-width:1px}
@media(max-width:600px){.strip{grid-template-columns:1fr}.compare{padding:10px}.compare select{font-size:14px}}
</style><main><nav>"""+nav+'<a href="#trace">实际计划 ↓</a></nav><div class="eyebrow">POSTGRESQL 18.7 &nbsp; / &nbsp; SF1 · STATIC READ</div>'+body+"""</main>
<script>document.querySelector('#mode').addEventListener('change',function(){document.querySelectorAll('.series').forEach((e,i)=>e.hidden=i!==Number(this.value))});
document.querySelectorAll('.strip a').forEach(a=>a.addEventListener('click',()=>document.getElementById(a.hash.slice(1)).open=true));</script></html>"""
assert page.count('class="series"')==3 and page.count('<summary>')==54
(out/(base+'.html')).write_text(page)
