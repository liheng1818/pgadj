from pathlib import Path
import csv,json,subprocess,shutil,sys,html,re
R=Path('results')
OUT=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path('../../../../output').resolve()
OUT.mkdir(exist_ok=True)
base='pgadj-0.8-G1'
def read(k):return list(csv.DictReader((R/(k+'.csv')).open()))
def j(k):return json.loads((R/(k+'.json')).read_text())
def table(cols,rows,l=1):
    return '| '+' | '.join(cols)+' |\n|'+'---|'*l+'---:|'*(len(cols)-l)+'\n'+'\n'.join('| '+' | '.join(str(i) for i in r)+' |' for r in rows)
def fv(x,k):return float(x[k])
def f(x,k,n=2):return f'{float(x[k]):,.{n}f}'
def ci(x,k,n=2):return f(x,k+'_lo',n)+'–'+f(x,k+'_hi',n)
gs=['KNOWS','MIXED'];qs=['G1','G2','G3','G4','G5'];arms=['T','V','N','E','VE']
names={'KNOWS':'纯图','MIXED':'混合图'}
label={'T':'纯遍历','V':'点时间','N':'点姓名长度','E':'边时间','VE':'点和边时间'}
look={(x['graph'],x['scope'],x['query'],x['arm']):x for x in read('summary')}
def sel(g,a,q='ALL',scope='loop'):return look[g,scope,q,a]
def overall(scope):
    data=[]
    for g in gs:
        for a in arms:
            r=sel(g,a,scope=scope)
            data.append([names[g],a+' '+label[a],f(r,'pg_ms'),f(r,'neo_ms'),f(r,'ratio')+'×',ci(r,'ratio'),f(r,'pg_added'),f(r,'neo_added')])
    return table(['子图','读取内容','pgadj ms','Block ms','耗时比','95% 区间','pgadj 增量','Block 增量'],data,2)
def per(g,scope):
    rows=[]
    for q in qs:
        row=[q]
        for a in arms:
            r=sel(g,a,q,scope);n=4 if q=='G1' else 3
            row.append(f(r,'pg_ms',n)+' / '+f(r,'neo_ms',n))
        rows.append(row)
    return table(['遍历','T 纯遍历','V 点时间','N 点姓名长度','E 边时间','VE 点边时间'],rows)
def incr():
    rows=[]
    for g in gs:
        for a in ['V','N','E']:
            x=sel(g,a)
            rows.append([names[g],a,f(x,'pg_vertex_fetch' if a!='E' else 'pg_edge_fetch',0),
                         f(x,'pg_ns_per_access',1),f(x,'neo_ns_per_access',1),f(x,'pg_vs_T')+'×',f(x,'neo_vs_T')+'×'])
    return table(['子图','模式','每组访问数','pgadj ns/次','Block ns/次','pgadj 相对 T','Block 相对 T'],rows,2)
def diag():
    return table(['子图','对象','T ms','取行验键 ms','含时间戳 ms','投影残差 ms','残差 95% 区间'],[
        [names[x['graph']],'点' if x['kind']=='vertex' else '边',f(x,'T_ms'),f(x,'fetch_ms'),f(x,'project_ms'),
        f(x,'project_increment_ms'),ci(x,'project_increment_ms')] for x in read('isolate')],2)
def sensitivity():
    return table(['子图','模式','前 8 轮耗时比','后 8 轮耗时比','pgadj 更快的输入数'],[
        [names[g],a,f(x,'first_ratio'),f(x,'last_ratio'),x['pg_faster_inputs']+' / 25'] for g in gs for a in arms for x in [sel(g,a)]],2)
def exp():
    w=j('work');rows=[]
    for i,q in enumerate(qs):
        s=w[i*5:i*5+5]
        rows.append([q,'出向' if q=='G5' else '双向',s[0]['depth'],*[f'{sum(x[k] for x in s):,}' for k in ['expanded','reached','examined']]])
    return table(['遍历','方向','最大跳数','展开点次数','去重终点数','检查邻接项数'],rows,2)
def acceptance():
    return table(['编号','部分','验收依据','状态'],[[x[k] for k in ('id','stage','evidence','result')] for x in read('acceptance')],3)
rds=read('rounds')
def misses(tag):return sum(int(x['reads']) for x in rds if x['phase']=='main' and x['engine']==tag)
def span(a,k):
    vals=[fv(sel(g,a),k) for g in gs];return f'{min(vals):.2f}–{max(vals):.2f}'
def slower(a):
    vals=[100*(1-fv(sel(g,a),'ratio')) for g in gs];return f'{min(vals):.1f}%–{max(vals):.1f}%'
def pair(a,k):return ' 和 '.join(f(sel(g,a),k,1) for g in gs)
def links():
    return '　·　'.join(f'[{title}](./{base}{suffix})' for title,suffix in [('汇总 CSV','-summary.csv'),('逐次计时 CSV','-samples.csv'),('验收清单','-acceptance.csv'),('Markdown','.md'),('源码与原始结果 ZIP','.zip')])
doc=f"""# pgadj 0.8-G1　属性回表与 Neo4j Block

**优先验证边时间戳内联。** 两张 SF1 子图中，pgadj 只读点时间戳的遍历总耗时比 Neo4j Block 低 {slower('V')}，逐条读边时间戳时则达到 Block 的 {span('E','ratio')} 倍。点和边都取时间戳时，pgadj 用时为 Block 的 {span('VE','ratio')} 倍。这里的结论针对五类遍历的 25 个输入合计，短查询要单独看。

{links()}

## 01　相同拓扑下，属性增加了多少耗时

测量单位为毫秒。每个输入取 16 轮中位数，再加总 25 个输入。耗时比为 pgadj 除以 Neo4j Block，小于 1 表示 pgadj 更快。两列增量分别与同一引擎、同一张图、同一套含属性数据的纯遍历 T 相减。pgadj 的三个 Store 沿用 F3 格式，未增加 Node XD 或属性覆盖。

{overall('loop')}

点时间为 Person.creationDate，点姓名为 Person.firstName 的 Unicode 字符数，边时间为 KNOWS.creationDate。时间戳为真实 SF1 毫秒整数。所有查询都累计属性值以验证实际读取，属性不改变 BFS 选路。VE 同时读取两类时间戳。两侧均通过服务器内游标完成，执行前后以独立 Python 结果核对。

## 02　为什么边值得先做

每图每种模式完成 25 个输入，访问 135,426 个去重终点和 3,369,458 个匹配邻接项，后者是前者的 **24.88 倍**。边在判重前读取，一条关系可能从不同端点被读到多次。点在判重后读取，排除起点，包含最末层。PG 的回表次数是执行器实际调用业务 Heap 取行的次数。Block 的读取次数是请求属性值的次数，不能解释为它也访问了同样多的独立页面。

{incr()}

点时间的增量在两库接近，pgadj 的总耗时优势主要来自更低的纯遍历耗时。边属性增量差距更明显。上表增量按每组的耗时差除以访问数得到，包含可见性路径变化、解码、字符计数及聚合。该均摊值不等于单次随机磁盘 I/O 延迟。在主测内核计时段，PG 的 shared_blks_read 合计为 {misses('pg')}，Neo4j 游标 faults 合计为 {misses('neo')}。缓存命中仍然需要定位、固定缓冲页、核对可见版本和访问属性。

### 单独归因　取行与投影

pgadj 另做 8 轮，同一个起点内随机交替 T、VF、V、EF 和 E。VF 或 EF 按相同根 TID 取行、执行快照和完整键核验，跳过时间戳提取与求和。V 和 E 在同一个可见元组槽中继续提取属性，全程没有第二次按 CTID 查表。下表与主测分别统计。

{diag()}

取行验键与含时间戳两列都包含基础遍历。残差为后者减去前者。按（取行验键 − T）/（含时间戳 − T）估算，纯图和混合图的边属性增量中，取行及验键分别占 {float(read("isolate")[1]["share"]):.1%} 和 {float(read("isolate")[3]["share"]):.1%}。纯图边投影残差的区间跨零，难以精确分离最后一步的成本。主键索引扫描数在计时前后保持不变。由于完全跳过回表还需覆盖字段及 MVCC 保护，G1 的差值不能直接当作下一版可达到的收益。

## 03　逐项服务端对照

每格按 **pgadj / Neo4j Block** 排列，单位 ms。各项为 5 个起点各自中位数的平均值。G1 到 G5 是沿用 F3 的五类遍历，和版本号中的 G1 含义不同。

### 纯图　9,892 个点，180,623 条边

{per('KNOWS','loop')}

### 混合图　35,387 个点，449,284 条边

{per('MIXED','loop')}

{exp()}

混合图增加 Tag、Place、Organisation，以及兴趣、地点、工作和就学关系。两张图只遍历 KNOWS，附加关系影响页面布局和类型选择。G4 在五个起点上共检查 1,806,085 项，约占全部边访问的 54%。请勿将总耗时当作业务请求按均匀概率混合后的吞吐量。

## 04　客户端请求到收到结果

同一次执行还从本机客户端发送 SQL 或 Bolt 请求开始计时，直到读完汇总。pgadj 通过 psycopg2 调用测试函数，Neo4j 通过 Bolt 调用只读过程。两端结果都很小，编码、响应行数、驱动和查询初始化开销不同。该指标是诊断接口往返，不能代替完整 SQL / Cypher 业务查询。

{overall('client')}

### 纯图　客户端毫秒

{per('KNOWS','client')}

### 混合图　客户端毫秒

{per('MIXED','client')}

## 05　文件布局与结果边界

- PostgreSQL 18.7，8 KiB 页，C32。点和边完整业务行留在两张 Heap 表，NODE、RXD、DENSE 保持原始 F3 页格式。属性模式使用根 TID、当前 MVCC 快照、HOT 可见版本及业务键核对。只读冻结图的业务行所在页均为 all-visible，T 仍检查 VM。未新增 Node XD，也未引入独立的邻接 B-tree。
- Neo4j Community 2026.11.0，实际格式 block-block-1.1，OpenJDK 21，堆 512 MiB。停库后解析两份 block.x1.db，每图 9,892 个 Person 均有 XD 引用，X1 属性区长度为零。本数据中的节点属性需通过扩展记录访问。没有单独隔离 Neo4j 的 XD 跳转、属性反序列化和大值读取，不能把 V−T 全算成 XD 成本。
- 两端持久化数据都在磁盘。给 Person 添加 SF1 全部原始字段，生日与创建时间为毫秒整数，语言及邮箱列表按原始分隔文本保存。为 KNOWS 添加时间戳。其余点边维持原拓扑字段。firstName 有 {j('names')['nonascii']} 个非 ASCII 值，UTF-8 字节长度中位数为 5，P95 为 11，最大为 37。N 测量读取与计数字符，不包含把字符串传给客户端。
- 两个引擎单独运行，进程固定 CPU 0、1，容器为 2 核配额和 8 GiB，数据库页缓存各 128 MiB。仅比较热缓存，单连接，本机 TCP。PG 开启 fsync、同步提交、整页写入和页校验，关闭 JIT 与 SQL 并行。两端运行时总内存、代码生成及调度仍有差异。
- 每库每图先校验，再预热 12 轮，主测 16 轮。每轮 25 个输入、5 种模式，双方采用相同随机序列。共 8,000 次双库主测、2,000 次 PG 取行归因，另有 6,000 次预热。客户端与服务端共用一次执行。未测试冷读、在线更新、B-tree、其他标签属性或完整 LDBC SNB。
- 95% 区间以相邻两轮为一块，按整块重采样 4,000 次。同引擎各模式保持配对，两个引擎独立抽样。区间仅描述这些固定输入的波动，未校正多重比较。两引擎分时运行，主机负载差异仍可能影响绝对比值。

### 前后半程稳定性

两张图每张都有 24 / 25 个输入在 E 模式下由 Block 领先。前后半程的耗时比有波动，主测合计的领先方向保持一致。点时间模式中，两图的单跳均值则都由 Block 领先。

{sensitivity()}

## 06　后续开发顺序

1. 先验证 KNOWS.creationDate 按关系类型选择性内联，保留 Edge Heap 作为权威数据。对比相同数据的 16 B 基础记录和增加 8 B 负载后的记录，同时报告每页容量、实际 Store 大小、回表率及 T 回归。
2. 增加按时间过滤的早期剪枝、只投影结果点、Top-K 后延迟读属性三组测试。G1 先固定访问量，实际查询可能提前淘汰大量边。
3. 点属性保留 Heap TID 一次获取的路径。若后续业务确实要求，再测定长及变长属性的选择性覆盖。独立 Node XD 暂缓。

## 07　新增验收

{acceptance()}

离线复核还会注入八种错误，覆盖点边访问数、结果值、展开工作量和 VM 计数。源码包中的 tests/g1/README.md 给出重跑命令及样本列说明。
"""
(OUT/(base+'.md')).write_text(doc)
for name in ('summary','acceptance','samples','seeds','isolate','inputs','rounds'):
    shutil.copyfile(R/(name+'.csv'),OUT/(base+'-'+name+'.csv'))
body=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=doc.encode()).decode()
def graphic():
    top=max(fv(sel(g,a),tag+'_ms') for g in gs for a in arms for tag in ('pg','neo'))
    scale=100*((int(top)//100)+1)
    out='<aside><div class="cap">25 个输入合计 · 服务端毫秒　<span class="pg">● pgadj</span>　<span class="neo">● Neo4j Block</span></div><div class="grid">'
    for g in gs:
        out+='<section><b>'+names[g]+'</b>'
        for a in arms:
            x=sel(g,a)
            out+='<div class="plot"><span>'+label[a]+'</span><div>'
            for tag in ('pg','neo'):
                val=fv(x,tag+'_ms')
                out+=f'<div class="bar {tag}"><i style="width:{100*val/scale:.3f}%"></i>{val:,.1f}</div>'
            out+='</div></div>'
        out+='</section>'
    return out+'</div></aside>'
body=body.replace('<h2',graphic()+'<h2',1)
body=re.sub(r'<table[^>]*>',r'<div class="scroll"><table>',body).replace('</table>','</table></div>')
body=re.sub(r'<colgroup>.*?</colgroup>',r'',body,flags=re.S)
body=re.sub(r'<h2 id="([^"]+)"',r'<h2 id="\1"',body)
css="""*{box-sizing:border-box}body{background:#f4f6f8;margin:0;color:#162f42;font:16px/1.72 system-ui,-apple-system,BlinkMacSystemFont,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}main{max-width:1110px;margin:auto;padding:35px 52px 65px;background:white;border-top:6px solid #107467}h1{font-size:clamp(25px,3vw,38px);line-height:1.35;margin:12px 0 20px}h2{font-size:23px;border-top:1px solid #cfdde2;padding-top:23px;margin-top:36px}h3{font-size:17px;margin:27px 0 8px}a{color:#006d60;text-underline-offset:4px;display:inline-block}p,li{max-width:950px}li{margin-bottom:10px}.scroll{overflow-x:auto;margin:14px 0 20px}table{border-spacing:0;font-size:14px;white-space:nowrap;width:100%;line-height:1.5}th,td{padding:10px 11px;border-bottom:1px solid #dae2e6}th{background:#18384c;color:white;text-align:left}td:first-child{font-weight:600}tr:nth-child(even) td{background:#f5f9fb}tr:hover td{background:#e6f3ef}.pg{color:#007269}.neo{color:#345eae}aside{margin-top:28px;border:1px solid #d3e1e3;padding:18px 22px;background:#fcfdfd;border-radius:9px}.grid{display:grid;grid-template-columns:1fr 1fr;gap:32px}.bar{font:600 12px/1.4 ui-monospace,monospace;display:flex;align-items:center;gap:7px;white-space:nowrap;width:calc(100% - 43px)}.bar i{height:9px;background:currentColor;flex-shrink:0;border-radius:1px}.plot{display:grid;align-items:center;grid-template-columns:90px auto;border-top:1px solid #e4ecef;padding:7px 0;font-size:13px}.cap{font-weight:600;color:#526677;margin-bottom:12px;font-size:14px}section b{font-size:17px}header{letter-spacing:1.5px;color:#087468;font-weight:700;font-size:12px}@media(max-width:840px){main{padding:23px 15px}.grid{grid-template-columns:1fr;gap:14px}aside{padding:13px}.plot{grid-template-columns:81px auto}table{font-size:13px}th,td{padding:8px}h2{font-size:20px}body{font-size:15px}}@media print{main{padding:0}table{font-size:9px}td,th{padding:4px}h2,h3{break-after:avoid}.scroll,aside{break-inside:avoid}*{print-color-adjust:exact}}"""
page='<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-G1 · SF1 属性读取热测</title><style>'+css+'</style></head><body><main><header>PGADJ　/　SF1　·　POSTGRESQL 18.7　×　NEO4J BLOCK</header>'+body+'</main></body></html>'
(OUT/(base+'.html')).write_text(page)
print('report',len(doc),len(page))
