from pathlib import Path
import csv,json,subprocess,shutil,sys,html,re
R=Path('results')
OUT=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path('../../../../output').resolve()
OUT.mkdir(exist_ok=True)
base='pgadj-0.8-G3'
def read(k):return list(csv.DictReader((R/(k+'.csv')).open()))
def j(k):return json.loads((R/(k+'.json')).read_text())
def table(cols,rows,l=1):
    return '| '+' | '.join(cols)+' |\n|'+'---|'*l+'---:|'*(len(cols)-l)+'\n'+'\n'.join('| '+' | '.join(str(i) for i in r)+' |' for r in rows)
def fv(x,k):return float(x[k])
def f(x,k,n=2):return f'{float(x[k]):,.{n}f}'
gs=['KNOWS','MIXED']
names={'KNOWS':'纯 KNOWS','MIXED':'混合图'}
modes=['T','E','VE','V','N']
labels={'T':'纯拓扑','E':'边时间戳','VE':'点和边时间戳','V':'点时间戳','N':'点姓名长度','SQL':'SQL 纯拓扑'}
queries=['G1','G2','G3','G4','G5']
summary=read('summary');ctrl=read('controls');spaces=read('space')
gates=read('targets')
iterations=read('iterations')
def get(g,a,q='ALL',s='loop',ref=False):
    return next(r for r in (ctrl if ref else summary) if (r['graph'],r['query'],r['arm'],r['scope'])==(g,q,a,s))
def space(g,k):return next(x for x in spaces if x['graph']==g and x['layout']==k)
def total(g,a):
    return get(g,a,s='sql' if a=='SQL' else 'loop',ref=True)
def pct(x):return f'{100*(x-1):+.1f}%'
def diff(r,k):return pct(fv(r,'over_'+k))
def ci(r,k):
    return f"{pct(fv(r,'over_'+k+'_lo'))} 至 {pct(fv(r,'over_'+k+'_hi'))}"
def ms(r,k):
    return f(r,k+'_ms',2 if r['query']=='ALL' else 4 if r['query']=='G1' else 3)
def sentence(g):
    t,e,b=total(g,'T'),total(g,'E'),total(g,'SQL')
    return f"- **{names[g]}** 与 G1 紧凑基线相比，纯拓扑遍历循环耗时变化 {diff(t,'g1')}，常规 BFS 的 SQL 往返耗时变化 {diff(b,'g1')}，读取边时间戳的遍历耗时变化 {diff(e,'g1')}。"
def goals():
    return table(['子图','模式','参考版本','阈值','G3 耗时变化','95% 区间','判定'],
        [[names[x['graph']],labels[x['arm']],{'g1':'G1 紧凑','compact':'G3 关内联'}[x['reference']],
          '≤ '+pct(fv(x,'limit')),pct(fv(x,'ratio')),pct(fv(x,'lower'))+' 至 '+pct(fv(x,'upper')),
          '通过' if x['result']=='PASS' else '未达标'] for x in gates],3)
def comparison(scope,mode=''):
    data=[]
    for g in gs:
        for q in (queries if mode else ['ALL']):
            for a in ([mode] if mode else modes):
                r=get(g,a,q,scope)
                data.append([names[g],q if mode else labels[a],ms(r,'g2'),ms(r,'g3'),diff(r,'g2'),ms(r,'neo'),f(r,'over_neo',3)+'×'])
    return table(['子图','查询' if mode else '读取内容','G2 ms','G3 ms','G3 较 G2','Block ms','G3 / Block'],data,2)
def by_graph(g,scope):
    rows=[]
    for q in queries:
        for a in modes:
            r=get(g,a,q,scope)
            rows.append([q,labels[a],ms(r,'g2'),ms(r,'g3'),diff(r,'g2'),ms(r,'neo'),f(r,'over_neo',3)+'×'])
    return table(['查询','读取内容','G2 ms','G3 ms','G3 较 G2','Block ms','G3 / Block'],rows,2)
def control_table(mode):
    rows=[]
    for g in gs:
        for q in queries+['ALL']:
            r=get(g,mode,q,'sql' if mode=='SQL' else 'loop',True)
            rows.append([names[g],q,ms(r,'g1'),ms(r,'compact'),ms(r,'g3'),diff(r,'g1'),diff(r,'compact')])
    return table(['子图','查询','G1 紧凑 ms','G3 关内联 ms','G3 开内联 ms','较 G1','较 G3 关内联'],rows,2)
def paired_sql():
    data=[]
    for g in gs:
        for q in queries+['ALL']:
            x=get(g,'SQL',q,'sql')
            data.append([names[g],q,ms(x,'g2'),ms(x,'g3'),diff(x,'g2'),ci(x,'g2')])
    return table(['子图','查询','G2 ms','G3 ms','变化','95% 区间'],data,2)
def physical():
    data=[]
    for g in gs:
        for k,title in [('compact','紧凑'),('g2','G2 内联'),('g3','G3 内联')]:
            x=space(g,k)
            data.append([names[g],title]+[f'{fv(x,t)/1048576:.3f}' for t in ('node','rxd','dense','total')]+[diff(x,'compact')])
    return table(['子图','布局','NODE MiB','RXD MiB','Dense MiB','合计 MiB','较紧凑'],data,2)
def layout():
    return table(['子图','版次','模式','G1 ms','本版 ms','较 G1'],[[names[r['graph']],r['stage'],labels[r['arm']],f(r,'g1_ms'),f(r,'g3_ms'),diff(r,'g1')] for r in iterations],3)
def observed():
    rows=[]
    for g in gs:
        hits=[r for r in read('diagnostics') if r['graph']==g]
        z=lambda k:sum(int(r[k]) for r in hits)
        rows.append([names[g]]+[f'{z(k):,}' for k in ['examined','packed','direct','covered_decodes']]+[f"{100*z('direct')/z('examined'):.2f}%"])
    return table(['子图','检查邻接项','紧凑键','直接消费','E 解码属性','直接消费比例'],rows)
def details():
    out=[]
    for g in gs:
        for a in ['T','E','VE']:
            x=get(g,a)
            out.append([names[g],labels[a],diff(x,'g2'),ci(x,'g2'),pct(fv(x,'over_g2_first')),pct(fv(x,'over_g2_last')),f(x,'over_neo',3)+'×'])
    return table(['子图','模式','G3 较 G2','95% 区间','前八轮','后八轮','G3 / Block'],out,2)
def exception_text(g,a):
    items=[get(g,a,q,'sql' if a=='SQL' else 'loop',True) for q in queries]
    return '、'.join(f"{x['query']}（{diff(x,'g1')}）" for x in items if fv(x,'over_g1')>1.05) or '无'
def explain():
    rows=[x for x in ctrl if x['arm']=='T' and x['query']!='ALL']
    mx=max(rows,key=lambda x:fv(x,'over_g1'))
    warnings=[names[x['graph']]+(' 的常规 SQL' if x['arm']=='SQL' else '的服务端循环') for x in gates if x['reference']=='g1' and x['arm']!='E' and fv(x,'upper')>1.05]
    return f"将两组子图按遍历深度拆成 10 项，服务端循环相对 G1 回退最大的是{names[mx['graph']]} 上的查询 {mx['query']}（{diff(mx,'g1')}）。按图汇总时，有 {len(warnings)} 项的 95% 区间上界超过 5%，包括{'和'.join(warnings)}。"
def misses():
    return sum(int(x['loop_cache_misses']) for x in read('acceptance'))
num_pass=sum(x['result']=='PASS' for x in gates if x['arm']!='E')
num_e=sum(x['result']=='PASS' for x in gates if x['arm']=='E')
z=j('g2filter')['G2-14'][0]
doc=f"""# pgadj 0.8-G3 边属性布局与多跳遍历

**5% 回退门槛通过 {num_pass} / 8 项，边属性收益门槛通过 {num_e} / 2 项。** 对两组 SF1 子图分别检查服务端纯拓扑循环和常规 BFS 的 SQL 往返时间，同时以 G1 和关内联的 G3 为参考。

{sentence('KNOWS')}
{sentence('MIXED')}

{explain()}

版本列中的 G1、G2、G3 代表 pgadj 版本。查询列中的 G1–G5 代表不同遍历深度。

本次重新测试 PostgreSQL 18.7 和 Neo4j Community 2026.11.0 Block。两组 SF1 子图均只沿 KNOWS 遍历。结果适用于冻结图、全可见页和热缓存。本次没有运行完整 LDBC SNB、Cypher 解析、并发更新或冷缓存测试。

## 1　G2、G3 与 Neo4j Block

下表是每张图 25 个输入的服务端循环耗时之和，单位为毫秒。每个输入取 16 次正式测量的中位数。变化为负代表耗时缩短，比值低于 1 代表 G3 更快。

{comparison('loop')}

**计时稳定性**　以下区间按连续两轮分块，同轮 PG 读数组合保留配对关系，Block 样本独立抽取。前八轮和后八轮有助于判断方向是否稳定。区间跨零时，不能仅凭点估计断言稳定提升。

{details()}

混合图较 G2 的纯拓扑耗时，前八轮为 {pct(fv(get('MIXED','T'),'over_g2_first'))}，后八轮为 {pct(fv(get('MIXED','T'),'over_g2_last'))}，合计的 95% 区间为 {ci(get('MIXED','T'),'g2')}。混合图的边属性读取区间为 {ci(get('MIXED','E'),'g2')}。本轮可以确认相对 G1 回表的收益，混合图相对 G2 的增益仍有波动。

## 2　验收结果

基线比较单独采集。G1 与 G3 关内联共享同一套紧凑索引，G3 开内联读取同样数据的第二对 Heap 与索引。三个版本在同一个 PostgreSQL 后端中交替运行。拓扑回退上限为 5%。边属性沿用 G2 的目标，较 G1 回表耗时至少降低 50%。目标按每张图 25 个输入中位数之和判断。下表同时展示 95% 区间，点估计通过不等于整个区间都达标。

{goals()}

### 纯拓扑循环

{control_table('T')}

短查询的绝对差异很小，请同时对照毫秒数。

### 常规 SQL 纯拓扑

直接执行 pgadj.bfs，消费全量结果并聚合计数、终点和及距离和。这里包含 SQL 建立绑定、结果物化、聚合和客户端往返。不能与仅计服务端循环或仅返回诊断值的客户端时间混算。

{control_table('SQL')}

相对 G1，纯图中 SQL 回退超过 5% 的查询有 {exception_text('KNOWS','SQL')}。混合图中{'没有超过阈值的查询' if exception_text('MIXED','SQL')=='无' else exception_text('MIXED','SQL')}。

纯图 G4 的 SQL 从 {ms(get('KNOWS','SQL','G4','sql',True),'g1')} ms 到 {ms(get('KNOWS','SQL','G4','sql',True),'g3')} ms。相同工作量的服务端遍历循环变化为 {diff(get('KNOWS','T','G4',ref=True),'g1')}。与本版关内联相比，开内联的 SQL 耗时变化为 {diff(get('KNOWS','SQL','G4','sql',True),'compact')}。现有数据无法把这项 SQL 差异归因于内联。后续应单独测量结果写入、聚合和绑定成本。

### 常规 SQL 与上一版对照

{paired_sql()}

## 3　物理设计与空间

{physical()}

较 G2，三个文件合计大小在纯 KNOWS 上变化 {diff(space('KNOWS','g3'),'g2')}，混合图上变化 {diff(space('MIXED','g3'),'g2')}。表中统计三个 Store 主文件，未计普通顶点表、边表、主键、绑定元页、临时排序文件和 WAL。文件位于磁盘，使用 PostgreSQL 8 KiB 页、共享缓冲和 Generic WAL。

```text
NODE 槽       [根 TID 与路由][键 →          ← 覆盖值]
RXD 每组      [键 0][键 1]…[键 n−1][值 0][值 1]…[值 n−1]
Dense 叶页    [页头与组标识][连续键区][连续值区][空闲]
Dense 内部页  [完整上界键 + 子页号]…
```

1. **键值分区**　NODE 的固定槽宽保持 80 / 104 B。RXD 槽和 Dense 叶页都在同一页内分别存放键和值。按方向和关系类型选择需要的组，只有属性读才解码值区。覆盖范围仍为一种关系的一列 bigint。顶点和边的权威值保留在两张 Heap，未增加 Node XD。
2. **按组无损编码**　覆盖组若所有邻点 ID ≤ 65,535，EID ≤ 16,777,215，根 TID 块号 ≤ 32,767，则可把邻点、EID、块号、行号依次放入 16、24、15、9 位。关系类型和方向来自组描述符。一个键占 8 B，另有 8 B 的值，单个 Dense 叶页可以容纳 504 项。任意成员超限则整组使用 C32 或 W64 的完整键，不截断或重新编号。未声明覆盖的组保留原格式。
3. **直接读取紧凑键**　明确指定覆盖类型的纯拓扑 BFS 把紧凑键批量复制到游标，释放页锁后逐条校验键顺序、范围和实时 VM 位。只有需要访问 Heap 时才还原完整的邻接记录。两种方向编码不同、未指定类型或要求属性时走通用游标。自环和并行边的结果已与普通路径比对。
4. **MVCC**　VM 默认关闭。仅冻结绑定且 all-visible 的页可以跳过取行。未覆盖的类型、空值、bigint 最小值及 VM 未命中的记录按根 TID 取可见 Heap 元组并复核业务键。精确 CTID 接口仍会访问 Heap。本版限隔离实验实例、管理员、主库非串行化 MVCC 快照，尚无在线 DML 或原地升级。

{observed()}

每张图一次 E 模式检查 3,369,458 条邻接项。G1 逐次访问边 Heap，G3 对覆盖时间戳的边 Heap 访问为 0。T 的属性解码计数为 0。混合图还含兴趣、工作、教育和地理位置四类边，未遍历这些关系。**规模限制**　这些 SF1 子图中，绝大多数被访问的组都满足紧凑键范围。更大的 EID、邻点 ID 或分散的根 TID 会降低压缩命中率。宽键回退已验证正确性，仍需在更大的图上验证性能。

## 4　逐查询服务端耗时

G1 至 G5 此处为查询编号，依次表示双向 1 跳、双向 1–2 跳、双向 1–3 跳、双向 1–5 跳、出向 1–8 跳。每行取 5 个起点各自测量中位数的平均值。G2 和 G3 列指 pgadj 版本。E 在去重前读取每条边的创建时间，V 对去重后的结果点读取创建时间，N 计算名字字符数，VE 同时累加点边时间戳。

### 纯 KNOWS

{by_graph('KNOWS','loop')}

### 混合图

{by_graph('MIXED','loop')}

## 5　诊断接口客户端耗时

同一工作量的客户端往返还包括协议与统计值返回。PG 通过 psycopg2 调用，Block 通过 Bolt 调用自定义过程。短查询尤其容易受协议成本影响。

{comparison('client')}

### 纯 KNOWS

{by_graph('KNOWS','client')}

### 混合图

{by_graph('MIXED','client')}

## 6　开发阶段与新增验收

- A 阶段新增 4 组。直接解析 8 KiB 文件，校验 NODE 尾部、RXD 偏移、Dense 叶页值区与末层遍历。出向查询解码无关入向值的问题已修复。
- B 阶段新增 5 组。覆盖紧凑键上界、宽键回退、504 与 505 条边的叶页分界、1,200 条平行边跨页定位、空值、极值和崩溃恢复。
- C 阶段新增 4 组。校验直接路径与通用路径一致、宽窄方向混用、根 TID 在 32,767 和 32,768 块的边界、全部 291 个合法行号，以及 6 个非法编码或有损写入的拒绝。
- 复跑 G2 的 13 组验收。把三组原有测试数据的 EID 提高到紧凑范围之外，以继续覆盖大槽位和混合宽度边界。用未加探针的构建再次执行真实 SF1 过滤，按时间戳中位数 {z['minimum']} 保留 {z['kept']:,} 条边。两组图、25 输入、VM 开关共 100 次 SQL 与独立 BFS 逐项一致。另跑 normal、node、rxd、dense、vm、f1、f2、f3，停库后检查页面校验和。

{layout()}

B 阶段曾将每个输入的 48 次样本直接取中位数，粗估纯图拓扑回退约 4.8%。按正式的轮内取中位数、再跨轮取中位数的口径，B 阶段纯图回退 6.0%。B 阶段读取分区压缩键，仍逐条展开成临时记录。C 阶段加入直接消费路径。B 的控制组使用两个后端，C 的控制组改用同一后端以减少调度偏差。两阶段的绝对差值同时受调度、测量时段和代码改动影响。

## 7　实验边界与复核

- 纯图 9,892 个 Person 和 180,623 条 KNOWS，混合图 35,387 个点和 449,284 条边。两张图均使用同一批 25 个起点与深度组合，通过输入散列、完整终点与距离摘要、访问量及属性求和检查。
- 2 个 CPU、8 GiB 容器配额，绑定 CPU 0、1。PG 使用 128 MiB shared_buffers、8 MiB work_mem、C32、关闭 JIT 和并行查询。Neo4j Block 1.1 使用 128 MiB 页缓存和 512 MiB JVM Heap。本次复制已停库的同源 Block 数据后启动并重新跑热测。两个引擎串行计时，无法去除跨时段的负载差异。
- 各 12 轮预热、16 轮正式测量。G2 与 G3 配对组每个输入按不同顺序执行两版。独立控制组对 T 和 SQL 每轮轮换 3 次并先取轮内中位数，E 每轮一次。按输入取正式轮中位数后汇总。控制组与配对组独立采集，因此 G3 的两组绝对耗时可以不同。95% 区间以 4,000 次重采样计算。
- 各引擎正式诊断循环记录的缓存未命中合计为 {misses()}。PG 记录 shared_blks_read，Neo4j 记录游标 faults。常规 SQL 对照未单独采集硬件 I/O。这些计数不能直接换算成设备读次数。
- 首次建立同后端对照表时，LIKE INCLUDING ALL 复制了图绑定，触发重建保护。该实例已剔除。对照表改用相同列定义和独立主键，重新从头跑完两张图。
- 源码包中 tests/g3/results 保存原始计时、逐项结果、样本、区间与回归证据。运行 python3 tests/verify_g3.py 可离线复核。完整复现步骤见 tests/g3/README.md。
"""
for item in ('summary','controls','diagnostics','targets','samples','space','seeds','acceptance','iterations'):
    shutil.copyfile(R/(item+'.csv'),OUT/(base+'-'+item+'.csv'))
(OUT/(base+'.md')).write_text(doc)
Path('../../docs/G3.md').write_text(doc)
body=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=doc.encode()).decode()
body=re.sub(r'<table[^>]*>',r'<div class="scroll"><table>',body).replace('</table>','</table></div>')
body=re.sub(r'<colgroup>.*?</colgroup>',r'',body,flags=re.S)
css=Path('../g1/report.py').read_text().split('css="""')[1].split('"""')[0]
css+=""".links{display:flex;gap:8px;flex-wrap:wrap}a{background:#e9f5f2;border-radius:6px;padding:6px 12px;font-size:14px}.links a:first-child{background:#006c61;color:white}pre{overflow:auto;padding:16px;color:#f6fbff;background:#173447;border-radius:5px}.old{color:#647882}.plot{grid-template-columns:62px auto}.bar{width:calc(100% - 64px)}.bar i{height:9px}td:not(:first-child),th:not(:first-child){text-align:right}code{overflow-wrap:anywhere}.scroll{overscroll-behavior-x:contain}.links{margin:1rem 0}.legend{color:#476275;font-size:13px}.bad{background:#fde9d4!important;color:#9c4004;font-weight:600}.pass{background:#e6f5eb!important;color:#00695b;font-weight:600}button{border:1px solid #94b6b9;cursor:pointer;background:#fff;color:#175451;font-size:14px;padding:4px 12px;border-radius:9px}button.active{background:#0b6e61;color:white}button:hover{border-color:#0b6e61}button:focus-visible{outline:3px solid #9daaca}.filters{margin-bottom:10px;display:flex;gap:7px;flex-wrap:wrap}section span{font-size:13px}"""
nav='<nav class="links">'+''.join(f'<a href="{base}{file}" download>{label}</a>' for file,label in [
    ('.zip','源码和原始数据'),('-summary.csv','逐项对比 CSV'),('-controls.csv','5% 验收明细'),('-space.csv','存储空间'),('.md','Markdown')])+'</nav>'
chart='<aside><div class="cap">服务端循环 · 每组 25 个输入合计，毫秒</div><div class="filters">'
for a in modes:
    chart+=f'<button type="button" data-mode="{a}" class="{"active" if a=="T" else ""}">{labels[a]}</button>'
chart+='</div>'
for a in modes:
    maximum=max(fv(get(g,a),key+'_ms') for g in gs for key in ['g2','g3','neo'])
    chart+=f'<div data-set="{a}" class="grid"'+(' style="display:none"' if a!='T' else '')+'>'
    for g in gs:
        chart+=f'<section><b>{names[g]}</b>'
        for tag,label,color in [('g2','G2','old'),('g3','G3','pg'),('neo','Block','neo')]:
            t=fv(get(g,a),tag+'_ms')
            chart+=f'<div class="plot"><span>{label}</span><div class="bar {color}"><i style="width:{100*t/maximum:.2f}%"></i>{t:,.2f}</div></div>'
        chart+='</section>'
    chart+='</div>'
chart+='<p class="legend">比较上一版与本版请看此图。与无内联版本的对照见第 2 节。</p></aside>'
script="""<script>
const options=Array.from(document.querySelectorAll('[data-mode]'));
function selectMode(a){
 for(const el of options){el.classList.toggle('active',el.dataset.mode===a);el.setAttribute('aria-pressed',String(el.dataset.mode===a));}
 for(const el of document.querySelectorAll('[data-set]'))el.style.display=(a===el.dataset.set?'grid':'none');
}
for(const el of options)el.addEventListener('click',()=>selectMode(el.dataset.mode));
selectMode('T');
for(const el of document.querySelectorAll('td')){
 if(el.innerText==='通过') el.classList.add('pass');
 if(el.innerText==='未达标') el.classList.add('bad');
}
</script>"""
body=body.replace('</h1>','</h1>'+nav+chart,1)
page='<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-G3 · SF1 边属性布局与多跳遍历</title><style>'+css+'</style></head><body><main><header>PGADJ　/　SF1　·　POSTGRESQL 18.7　×　NEO4J BLOCK</header>'+body+'</main>'+script+'</body></html>'
(OUT/(base+'.html')).write_text(page)
print('report',len(doc),len(page))
