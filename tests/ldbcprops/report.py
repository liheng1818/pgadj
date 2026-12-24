from pathlib import Path
import csv,sys,subprocess,re,json,shutil,html
out=Path(sys.argv[1] if len(sys.argv)>1 else '../../../../output').resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-G4-ldbc'
def read(f):return list(csv.DictReader(open('results/'+f+'.csv')))
def row(head,rows):
    return '| '+' | '.join(head)+' |\n|---|'+'---:|'*(len(head)-1)+'\n'+'\n'.join('| '+' | '.join(x)+' |' for x in rows)
def num(v):return f'{float(v):.3f}'
def pct(v):return f'{float(v):+.1f}%'
def band(r):return pct(r.get('low',r.get('lo')))+' 至 '+pct(r.get('high',r.get('hi')))
core=['IS1','IS3','IC1','IC11']
cs={r['query']:r for r in read('comparison')}
ps={r['query']:r for r in read('pair-effects') if r['mode']=='rewrite'}
main=row(['业务查询','参数数','pgadj 常规 SQL','pgadj 按 VID 查','Neo4j Cypher','按 VID / Neo4j'],
 [[k+' '+cs[k]['meaning'],str(8 if k=='IC1' else 16),num(cs[k]['pg_ms']),num(ps[k]['variant']),num(cs[k]['neo_ms']),f"{float(ps[k]['variant'])/float(cs[k]['neo_ms']):.2f}×"] for k in core])
pair=row(['业务查询','同轮常规 SQL','同轮按 VID 查','耗时变化','95% 区间'],
 [[k,num(ps[k]['baseline']),num(ps[k]['variant']),pct(ps[k]['pct']),band(ps[k])] for k in core])
labels=['一跳加好友姓名','一跳加好友时间','一跳同时取点边','已有姓名再加好友时间','两跳加点创建时间','两跳加姓名','工作边加入职年']
def costs(rows):
    assert len(rows)==7
    return row(['增量实验','基准 ms','加属性 ms','增量 ms','相对变化','95% 区间'],
        [[label,num(r.get('base_ms',r.get('baseline'))),num(r.get('with_ms',r.get('variant'))),num(r.get('change_ms',r.get('ms'))),pct(r['pct']),band(r)] for label,r in zip(labels,rows)])
def engine(k):return [r for r in read('effects') if r['engine']==k]
alt=[r for r in read('pair-effects') if r['mode']=='projection']
profiles=read('pair-plans')
def total(k,v,f):return str(sum(int(r[f]) for r in profiles if r['variant']==v and r['query']==k))
ops=row(['项目','常规全表扫描','改写后全表扫描','改写后 VID 主键查找','改写后图函数调用'],
 [[k,*[total(k,v,f) for v,f in [('q','seq_loops'),('alt','seq_loops'),('alt','vid_probes'),('alt','graph_calls')]]] for k in core+['V','BN']])
doc=f"""# 真实 LDBC 查询里，读点和边属性要花多少时间？

pgadj 0.8-G4 · PostgreSQL 18.7 · Neo4j Community 2026.11.0 Block 1.1 · SF1 静态热缓存

**本次最明显的成本是取大量未覆盖的顶点属性。** 按 VID 查询时，两跳去重再读姓名让 pgadj 从 1.401 ms 增至 6.688 ms，Neo4j 从 4.149 ms 增至 7.537 ms。只读内联的点创建时间时，pgadj 增量是 0.199 ms。姓名与时间的类型、列数及统计运算不同，两者的差值包含取行、连接和字符串处理。

## 1　四条业务查询

{main}

单位为毫秒。每个参数取 16 个正式轮次的中位数，再按参数等权平均。每次都从业务 ID 开始，计时包含本机客户端发出请求、服务器执行、排序、取回和解码完整结果。最后一列低于 1 表示按 VID 的 SQL 更快。四项都使用查询要求的完整字段和顺序。IC11 的 5 组空结果也保留。

**常规 SQL 下 Neo4j 四项都更快。** 手工换成等价的按 VID 点查写法，pgadj 在 IS1、IS3、IC11 上耗时更低，IC1 仍约为 Neo4j 的 4.1 倍。两版 SQL 均使用现有函数和索引，优化器尚不会自动完成这项改写。第一列 pgadj 和 Neo4j 为第一轮独立测量，按 VID 的 SQL 来自随后配对复测。跨库结果可能受不同时段调度以及 Python 驱动和协议影响。

### 同一 PostgreSQL 实例内的 SQL 配对

{pair}

两种 SQL 交替先后执行。以 IS3 为例，原查询的一个起点只返回 56 个好友，规划器给图函数估计 1,000 行，却扫描了全部 35,387 行顶点并建哈希表。改写通过 LATERAL 子查询明确单个 VID 最多匹配一行，实际选中 vertex_pkey。仍要访问顶点 Heap。IC11 还将好友和工作候选求交放在读取姓名之前。

{ops}

表内数量来自对所有参数各执行一次 EXPLAIN ANALYZE 的合计。全表扫描只统计 vertex 顺序扫描。V 是一跳姓名，BN 是两跳姓名。普通 SQL 通过 vertex_pkey 取非覆盖字段会访问 Heap，这些访问不包含在 pgadj.last_scan 的图游标回表数里。

## 2　把点属性和边属性分开测

下面是根据业务查询拆出的诊断组，独立于上面的四个完整查询。索引、字段值与可见性配置全部保持不变。每个对照只改变请求的属性，返回一行计数和聚合值以减少传输量。属性增量包含属性访问、依赖的关联操作及求和或字符数计算。不能把它直接当成一次 Heap Fetch 或 XD 页访问的耗时。

### pgadj，按 VID 查找

{costs(alt)}

### Neo4j Block，正常 Cypher

{costs(engine('neo'))}

### pgadj，保留第一轮常规 SQL

{costs(engine('pg'))}

- **一跳好友。** 16 个起点合计 1,689 个好友。姓名为 firstName 和 lastName 的字符数之和，边属性为 KNOWS.creationDate。pgadj 单独加边时间只增加约 0.003 ms，区间跨零。已有姓名再加边时间约增加 0.038 ms。Neo4j 单独加边时间增加约 0.351 ms。一跳姓名在 Neo4j 上的区间跨零。
- **两跳顶点。** 按最短层去重并排除起点，16 个输入合计 68,336 个结果。按 VID 查姓名时，pgadj 增加约 5.29 ms，Neo4j 增加约 3.39 ms。pgadj 的拓扑基线耗时低，因而相对增幅更高，完整耗时仍略低于本轮 Neo4j。点创建时间走 pgadj.bfs_vertex，姓名通过顶点关系表查询。
- **工作经历。** 用 IC11 的国家参数找到公司与雇员，分别只计数和再汇总 WORK_AT.workFrom。16 个输入只有 445 条工作边，两库增量区间都跨零。样本不足以断言自然边回表没有成本。这个分支不含 IC11 最后的好友交集与排序。
- 未修改属性长度或迁移属性，没有关闭 VM、撤销覆盖、清空缓存、禁用连接算法或强制访问 Heap。区间跨零时，正负小变化不宜解读为稳定差异。

## 3　存储和访问证据

| 观测对象 | 本次实际结果 | 证据范围 |
|---|---:|---|
| pgadj 读取 KNOWS 创建时间 | 1,689 条内联，0 次边回表 | IS3 每个参数执行一次 |
| pgadj 两跳读取顶点创建时间 | 68,336 次命中，0 次顶点回表 | BH 每个参数执行一次 |
| pgadj 两跳读取姓名 | 68,336 次 VID 主键查找 | BN 点查版，访问非覆盖列 |
| pgadj 读取 WORK_AT 工作年份 | 445 次边回表 | WE 按实际公司逐项重放核验 |
| Neo4j Person | 9,892 个带 XD 引用，X1 属性字节均为 0 | 停库后检查原始 block.x1.db |
| Neo4j 其他顶点 | 25,495 个有 X1 属性且无 XD 引用 | 同一份原始导入 |

Neo4j 支持 X1 内联。本次完整的 Person 记录使用了 Node XD。组织、地点和标签则保留 X1 内联能力。读取 XD 属于图存储内部的额外访问。PostgreSQL 的回表需要按索引或根 TID 取到可见的关系元组。两者都可能命中缓存，不能按同样次数折算成磁盘 I/O。Neo4j PROFILE 的 DB Hits 也不能直接换算成 XD 读取次数。没有逐条测量 Neo4j 边在 X1、Relationship XD 和 Dense 之间的分布。

pgadj 只覆盖一个 bigint 点属性 creationDate，以及 KNOWS 的 bigint 创建时间。工作年份和毕业年份按类型保存在边表的 property_value，走常规未覆盖路径。点表中的字符串保留原始数据。pgadj.enable_vm 开启，普通 VACUUM ANALYZE 后顶点页 658/664、边页 3,579/3,592 全可见，未人为设定可见位。计划复核中 PostgreSQL 共享块读取和 Neo4j 页缓存缺失均为 0。

## 4　对下一步设计的含义

1. **先让图函数提供合理的行数估计。** IS3 的属性读取成本中，错误的全表扫描占了大头。让规划器根据起点度数和关系类型选择少量点查或批量连接。
2. **给非覆盖点属性增加批量取行能力。** 复用 NODE 已记录的根 TID，按 Heap 页分组、按快照验证 HOT 链、按原遍历顺序输出。优先验证姓名等变长字段，同时保留 SQL 主键点查作为对照。
3. **IC1 单独优化。** 8 个输入的改写版仍调用 880 次图函数，三个关系分支会重复打开读取器。需要用批量 Expand 和属性投影分项验证。现有数据不能把 IC1 的全部差距归因于属性溢出。

## 5　测试范围和可复核性

- 使用真实 LDBC SNB SF1 静态文件中 Person、Place、Organisation、Tag 及七组关系的全部行，共 35,387 点、458,693 边。保留这四个查询需要的业务数据，未导入消息和论坛等无关实体。没有运行官方混合读写驱动或全套 21 条读查询。
- 两库依次运行在同一台机器，CPU 0、1，2 核配额，内存上限 8 GiB。PG shared_buffers 128 MiB，work_mem 8 MiB，JIT 及并行查询关闭。Neo4j 页缓存 128 MiB，JVM Heap 512 MiB。均为磁盘持久化实例的热测。Neo4j 使用 Cypher 5 原始模板，IC1 两处空值比较修正为 IS NULL。SQL 使用未改动的 pgadj 0.8-G4 普通构建。
- 按验证流顺序选取不同且存在的 Person ID。四个业务查询 56 组参数，九项诊断 144 组。结果按 CSV 独立计算并对照每次返回的完整摘要。IC1 仅对无序的两个组织列表规范顺序。
- 各 12 轮预热、16 轮正式计时，输入顺序固定种子随机化。95% 区间以相邻两轮为块，4,000 次重采样，组内配对。区间描述本次选定参数的轮次波动，不代表全部 SF1 用户。普通查询及配对复测分别导出计划，计划采集不进入计时。Neo4j 第一遍计时后导出程序未处理无子项的叶算子，修正后使用同一个库重启并预热采集计划，保留原始正式样本。
- 下载包中 tests/ldbcprops 包含 SQL、Cypher、参数、计时、计划、独立校验和复算脚本。运行 python3 verify.py 可离线验证。原始 SF1 数据和数据库二进制不在下载包中。
"""
(out/f'{name}.md').write_text(doc)
Path('../../docs').mkdir(exist_ok=True)
Path('../../docs/G4-ldbc.md').write_text(doc)
for x in ['comparison','effects','pair-effects','summary']:
    shutil.copyfile(f'results/{x}.csv',out/f'{name}-{x}.csv')
body=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=doc.encode()).decode()
body=re.sub('<colgroup>.*?</colgroup>','',body,flags=re.S)
body=re.sub(r'<table[^>]*>',r'<div class="scroll"><table>',body).replace('</table>','</table></div>')
nav='<nav>'+''.join(f'<a href="{name}{f}" download>{label}</a>' for f,label in [('.zip','源码与原始样本'),('.md','Markdown'),('-comparison.csv','跨库对照'),('-effects.csv','属性增量'),('-pair-effects.csv','配对复测')])+'</nav>'
boxes=''
for k in core:
    values=[float(cs[k]['pg_ms']),float(ps[k]['variant']),float(cs[k]['neo_ms'])]
    bars=''.join(f'<div class="row"><span>{label}</span><i style="width:{100*v/max(values):.2f}%;background:{c}"></i><b>{v:.2f}</b></div>' for label,v,c in zip(['PG 常规','PG 点查','Block'],values,['#8999ad','#027365','#d37732']))
    boxes+=f'<section><strong>{k}　{cs[k]["meaning"]}</strong>{bars}</section>'
body=body.replace('</h1>','</h1>'+nav,1).replace('</h2>','</h2><div class="grid">'+boxes+'</div><small>单位 ms，每个查询单独缩放，条越短耗时越低。</small>',1)
css="""*{box-sizing:border-box}body{margin:0;background:#f4f7f9;font:16px/1.73 system-ui,"Noto Sans CJK SC",sans-serif;color:#20364b}main{max-width:1080px;margin:auto;padding:32px 44px;background:white}header{font-size:13px;color:#087266;letter-spacing:2px;font-weight:700}h1{font-size:clamp(25px,4vw,35px);line-height:1.35}h2{margin-top:42px;border-top:2px solid #a2cac4;padding-top:24px;font-size:24px}h3{font-size:19px;color:#165a58}p,li{overflow-wrap:anywhere}li{margin:.65em 0}nav{display:flex;flex-wrap:wrap;gap:8px}nav a{padding:7px 12px;background:#e9f4f1;color:#085c56;text-decoration:none;border-radius:6px;font-size:14px}nav a:first-child{color:white;background:#006b5e}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}section{background:#f4f7f9;border-radius:8px;padding:16px}.row{margin:6px 0;display:grid;grid-template-columns:72px 1fr 59px;align-items:center;font-size:14px;gap:8px}.row i{height:11px;border-radius:2px}.row b{text-align:right;font-variant-numeric:tabular-nums}small{color:#50697d}.scroll{overflow:auto;margin:18px 0}table{border-collapse:collapse;width:100%;white-space:nowrap;text-align:right;font-size:14px;font-variant-numeric:tabular-nums}thead{background:#153a4b;color:white}th,td{padding:9px 11px;border-bottom:1px solid #dce6eb}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f5f8fa}tbody tr:hover{background:#ddf2ea}@media(max-width:700px){main{padding:20px 15px}.grid{grid-template-columns:1fr}h2{font-size:21px}body{font-size:15px}td,th{padding:7px}}"""
page='<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj G4 · LDBC 属性开销实测</title><style>'+css+'</style></head><body><main><header>PGADJ　/　SF1　·　POSTGRESQL 18.7　×　NEO4J BLOCK</header>'+body+'</main></body></html>'
(out/f'{name}.html').write_text(page)
