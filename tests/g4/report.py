from pathlib import Path
import csv,json,subprocess,shutil,sys,html,re
R=Path('results')
OUT=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path('../../../../output').resolve()
OUT.mkdir(exist_ok=True)
base='pgadj-0.8-G4'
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
labels.update({'TV':'强制顶点回表','P':'SQL 点时间戳'})
summary=read('summary')
gates=read('targets')
def get(g,a,q='ALL',s=None):
    s=s or ('sql' if a in ('P','SQL') else 'loop')
    return next(r for r in summary if (r['graph'],r['query'],r['arm'],r['scope'])==(g,q,a,s))
def pct(x):return f'{100*(x-1):+.2f}%'
def diff(r,k):return pct(fv(r,'over_'+k))
def ci(r,k):return f"{pct(fv(r,'over_'+k+'_lo'))} 至 {pct(fv(r,'over_'+k+'_hi'))}"
def gate_table():
    rows=[]
    for g in gs:
        for a in ('T','SQL'):
            r=get(g,a)
            for k in ('g3','off'):
                rows.append([names[g],labels[a],{'g3':'G3','off':'G4 关点覆盖'}[k],f(r,k+'_ms'),f(r,'cover_ms' if k=='off' else 'g4_ms'),diff(r,k),
                           ci(r,k),'通过' if fv(r,'over_'+k)<=1.05 else '未达标'])
    return table(['子图','项目','对照','对照 ms','G4 ms','耗时变化','95% 区间','5% 上限'],rows,3)
def main_table(g=None,scope='loop'):
    rows=[]
    for u in gs if not g else [g]:
        for q in (queries if g else ['ALL']):
            for a in modes:
                r=get(u,a,q,scope)
                n=4 if q in ['G1','G2'] else 3
                rows.append([q if g else names[u],labels[a],f(r,'g3_ms',n),f(r,'g4_ms',n),diff(r,'g3'),f(r,'neo_ms',n),
                             f"{fv(r,'neo_ms')/fv(r,'g4_ms'):.2f}×"])
    return table(['查询' if g else '子图','读取内容','G3 ms','G4 ms','较 G3','Block ms','Block / G4'],rows,2)
def attrib():
    rows=[]
    for g in gs:
        for a,k in [('TV','g3'),('V','off'),('P','off'),('VE','g3')]:
            r=get(g,a)
            rows.append([names[g],labels[a],'G3' if k=='g3' else 'G4 关点覆盖',f(r,k+'_ms'),f(r,'cover_ms' if k=='off' else 'g4_ms'),diff(r,k),ci(r,k)])
    return table(['子图','项目','对照','对照 ms','G4 ms','变化','95% 区间'],rows,3)
def sql_table():
    rows=[]
    for g in gs:
        for q in queries:
            t=get(g,'SQL',q)
            p=get(g,'P',q)
            rows.append([names[g],q,f(t,'g3_ms',3),f(t,'g4_ms',3),diff(t,'g3'),f(p,'off_ms',3),f(p,'g4_ms',3),diff(p,'off')])
    return table(['子图','查询','拓扑 G3','拓扑 G4','拓扑变化','点属性关','点属性开','点属性变化'],rows,2)
def breakdown():
    rows=[]
    for g in gs:
        for q in queries:
            t=get(g,'T',q)
            u=get(g,'SQL',q)
            rows.append([names[g],q,diff(t,'g3'),diff(t,'off'),diff(u,'g3'),diff(u,'off')])
    return table(['子图','查询','内核较 G3','内核较关覆盖','SQL 较 G3','SQL 较关覆盖'],rows,2)
def missed(k):
    bad=[names[r['graph']]+' '+r['query']+' '+labels[r['arm']]+' '+pct(fv(r,'ratio')) for r in gates if r['reference']==k and r['query']!='ALL' and r['point']=='MISS']
    return '、'.join(bad) if bad else '无'
def stages():
    return table(['子图','阶段','项目','G3 ms','G4 ms','变化'],[
        [names[r['graph']],r['stage'],labels[r['arm']],f(r,'g3_ms'),f(r,'g4_ms'),diff(r,'g3')]
        for r in read('iterations') if r['arm'] in ['T','SQL']],3)
def sizes():
    return table(['子图','点覆盖','NODE B','RXD B','Dense B','合计 B'],[
        [names[r['graph']],'开启' if r['layout']=='g4' else '关闭',*[f(r,k,0) for k in ['node','rxd','dense','total']]] for r in read('space')],2)
def calc(k,q):
    r=[r for r in gates if r['reference']==k and (r['query']=='ALL')==q]
    return f"{sum(x['point']=='PASS' for x in r)}/{len(r)}"
def interval(k):
    r=[r for r in gates if r['reference']==k and r['query']=='ALL']
    return f"{sum(x['upper']=='PASS' for x in r)}/{len(r)}"
def pair(a,k):return ' 和 '.join(diff(get(g,a),k) for g in gs)
def speeds(a):return ' 和 '.join(f"{fv(get(g,a),'neo_ms')/fv(get(g,a),'g4_ms'):.2f}×" for g in gs)
def misses():return sum(int(x['loop_misses']) for x in read('acceptance') if x['stage'] in ['E','Block'])
def cross():
    data=[]
    for r in read('crosscheck'):
        if r['query']=='G4' and r['reference']=='off' or r['query']=='ALL' and (r['reference']=='off' or r['arm']=='N'):
            data.append([names[r['graph']],r['query'],labels[r['arm']],*[pct(fv(r,k)) for k in ['main','reverse','geomean']],
                        pct(fv(r,'lower'))+' 至 '+pct(fv(r,'upper'))])
    return table(['子图','查询','项目','完整测量','交换顺序','等权几何平均','95% 区间'],data,3)
def grouped():
    rows=[]
    for g in gs:
        for q in ['G3','G4','G5','ALL']:
            v=[r for r in read('diagnostics') if r['graph']==g and q in ('ALL',r['query'])]
            items=sum(int(r['route_rows']) for r in v)
            pages=sum(int(r['route_pages']) for r in v)
            rows.append([names[g],q,f'{items:,}',f'{pages:,}',f'{items/pages:.1f}' if pages else '—'])
    return table(['子图','查询','分组顶点','NODE 页访问','每次页访问处理顶点'],rows,2)
doc=f"""# pgadj 0.8-G4 · 顶点回表和热点属性内联

PostgreSQL 18.7 · Neo4j Community 2026.11.0 Block 1.1 · LDBC SNB SF1 两张静态子图 · 只测热缓存

**主要结论**　顶点创建时间直接存入 NODE 的预留空间后，普通顶点属性 SQL 比同版关覆盖的耗时变化为 **{pair('P','off')}**，依次对应纯 KNOWS 和混合图。纯拓扑内核较上一版 G3 的变化为 **{pair('T','g3')}**，普通拓扑 SQL 为 **{pair('SQL','g3')}**。在两张图的 25 组输入上，NODE、Relationship XD、Dense 的文件总字节数都没有增加。

## 1　纯拓扑的 5% 上限

主对照为同轮实测的 G3。分子是 G4 开启点覆盖后的时延，查询只走拓扑。第二个对照是使用相同 G4 代码和独立图文件，关掉点覆盖，保留 G3 的边覆盖。两组对照分别测量了开启点覆盖的图，因此两行的 G4 数值会有差异。每个数值为 25 组输入的中位数之和，单位毫秒。负值表示时延降低。后文表格中的 G4 版本指 0.8-G4，查询列的 G4 指五跳 BFS。

{gate_table()}

- 相对 G3，汇总通过 {calc('g3',True)}，逐项通过 {calc('g3',False)}。汇总 95% 区间上界也满足 5% 的有 {interval('g3')}。
- 相对同版关点覆盖，汇总通过 {calc('off',True)}，逐项通过 {calc('off',False)}。汇总区间上界满足 5% 的有 {interval('off')}。超限的是{missed('off')}。
- 主判定依据是未舍入的点估计。区间表示这组轮次的波动，不能保证每次请求都满足同样的上限。

纯 KNOWS 的 G5 是最多八跳出向遍历。单独比较本版开关点覆盖，普通 SQL 平均由 {f(get('KNOWS','SQL','G5'),'off_ms',3)} ms 变为 {f(get('KNOWS','SQL','G5'),'cover_ms',3)} ms，95% 区间为 {ci(get('KNOWS','SQL','G5'),'off')}，目前无法确认是否存在稳定回退。相同查询的遍历内核变化为 {diff(get('KNOWS','T','G5'),'off')}，而普通 SQL 相对 G3 的变化为 {diff(get('KNOWS','SQL','G5'),'g3')}。

{breakdown()}

## 2　对象复用与点属性覆盖各节省多少

{attrib()}

- 强制顶点回表的诊断组 TV 关闭顶点 VM 路径，边仍检查 VM。每图每组 25 个输入包含 135,451 次顶点访问，含 25 个起点。G3 在每次回表时创建取行对象，G4 每次遍历按需创建一套，整组只需 25 套。该对比也包含其他遍历改动，不能把全部时间差只算给对象复用。
- 读取点时间戳的 V 组只取新发现的顶点。比较 G4 开关点覆盖，保持执行代码、边覆盖和输出一致。每图每组有 135,426 次顶点属性读取，开启后全部内联命中，顶点 Heap 取行从 135,426 降到 0。对照组即使已复用对象仍须取行。G3 的 V 和两版姓名探针沿用已有的复用槽。
- 普通 SQL 的 P 组实际调用 pgadj.bfs_vertex 并汇总行数、VID、距离和点时间戳。顶点属性不要求额外 SQL JOIN。相比同版纯拓扑 SQL，多返回并汇总一列的总增量分别为 {', '.join(f"{fv(get(g,'P'),'g4_ms')-fv(get(g,'SQL'),'g4_ms'):.2f} ms" for g in gs)}。
- 姓名为变长 text，此版没有覆盖。姓名长度诊断的时延相对 G3 变化为 {pair('N','g3')}，仍有 135,426 次顶点回表。两图的一跳姓名读取分别慢了 {diff(get('KNOWS','N','G1'),'g3').lstrip('+')} 和 {diff(get('MIXED','N','G1'),'g3').lstrip('+')}。大层分组带来的总时延收益不能外推到小查询。

### 常规 SQL 逐查询对比

单位毫秒。每行是五个起点的平均时延。拓扑使用 pgadj.bfs，点属性使用 pgadj.bfs_vertex。点属性两列均为本版实测，方便单独观察内联的影响。

{sql_table()}

## 3　和 Neo4j Block 的对比

两库均在服务端执行多跳 BFS、去重和指定属性的累加。Block 使用既有 Java 存储游标过程，pgadj 使用 C 探针。下表的倍率等于 Block 耗时除以 G4 耗时，高于 1 表示 G4 更快。纯拓扑合计倍率为 {speeds('T')}，点时间戳为 {speeds('V')}。这些数据不能外推为任意 Cypher 查询或完整 LDBC 工作负载的倍率。

{main_table()}

### 纯 KNOWS · 五种读取方式

{main_table('KNOWS')}

### 混合图 · 五种读取方式

{main_table('MIXED')}

### 诊断调用的客户端往返

包含请求、服务器调用和传回统计值。pgadj 使用本机 PostgreSQL 协议，Neo4j 使用 Bolt。该表记录的是探针请求总耗时，普通 SQL 的返回与聚合开销见第 2 节。

{main_table(scope='client')}

## 4　为什么继续改遍历路径

第一版加入属性投影后，纯 KNOWS 的拓扑内核比 G3 慢了 11.77%。随后把路由直接解码到调用者的结构体，省去固定长度的清零和复制。NODE 地址按固定槽宽计算，紧凑边可直接提取块号，顶点与边分别固定各自的 VM 映射页。每次检查仍读取当前可见位。表中 C 是第一版，D 加入上述改动，E 是最终版，分别与自己同轮的 G3 比较。E 还做了配对方式的调整，阶段之间的变化不能全部归功于单一改动。

{stages()}

### 中间版 D 的建图顺序复测

阶段 D 的完整测量先建点覆盖图，复测先建关覆盖图。两次均独立初始化实例，使用相同 25 组输入和预热、测量轮数。附加复测只选取纯拓扑内核、普通拓扑 SQL 以及姓名长度。拓扑以 G4 关覆盖为对照，姓名以 G3 为对照。下表保留两次各自的比值和等权几何平均，最终判定只使用阶段 E 的全量数据。

{cross()}

交换建图顺序后，D 的纯 KNOWS 五跳内核仍比同版关覆盖慢 15.31%，混合图五跳 SQL 慢 14.84%。三方轮换时，G3 与关点覆盖版本共享一份图，另一个版本单独用一份图，访问频次不同。调换顺序不能消除这一差异。复测模式也更少，无法据此判定建图顺序是原因。

### 最终版 E 的宽层读取

每层待展开顶点至少 256 个，NODE 页数不大于该层顶点数，且剩余 work_mem 足够时，按 NODE 块号分组读取。每次持共享锁只解码所在页需要的路由，释放后逐个验证顶点可见性。路由、点属性和输出按队列次序消费。每层退出时释放临时向量。深度上限处只校验终点，另有独立统计。下表按五个起点合计，页访问仅统计实际分组的非终点，不代表磁盘读。

{grouped()}

最终版把 G3 对 G4、G4 关对开拆成相邻的两对，轮换先后顺序。每组拓扑内核和 SQL 对两份物理图各调用两次。G3 与关点覆盖仍使用同一份图。两次开启覆盖的测量在原始样本中分别标为 g4 和 cover。

## 5　存储、事务和 SQL 接口

{sizes()}

- 点与边仍由 PostgreSQL Heap 持久化。一个图可显式选择一个非键、实际存储的 bigint 顶点属性，作用于所有顶点标签。边属性仍独立选择关系类型及 bigint 列。这里两者都选 creationdate。没有新增 Node XD 文件。
- 8 KiB NODE 页保留 128 B 页头。C32 每槽 80 B、每页 100 槽，W64 每槽 104 B、每页 77 槽。槽内 0–5 为根 TID，6–7 为标签，8–15 为点属性，16–31 为 XD 与 Dense 引用。原有尾部空白的第 8160–8175 字节标记 NULL，最后 16 B 标记占用。NULL、零和有符号 64 位边界可区分。
- PostgreSQL 使用冻结图、有效 MVCC 快照、代际校验和 DML 防护。pgadj.enable_vm 默认关闭。开启后，只有覆盖列匹配且根 TID 所在 Heap 页为 all-visible 时才能直接使用内联值。其他情况按当前快照沿 HOT 链查找，核对 VID 和标签。回表句柄和槽仅在当前读取器内复用，不复用行内容或可见性判断。
- 仅在独立新实例安装并重建图，保留原数据库作为回退。当前为管理员实验接口，尚未覆盖在线写入、SERIALIZABLE、备库读取或任意变长属性。索引主文件字节不变也不意味着建图时间和 WAL 写入量不变。

```sql
-- 以已加载的 vertex 和 edge 表为例
VACUUM (FREEZE, ANALYZE) vertex;
VACUUM (FREEZE, ANALYZE) edge;
SELECT pgadj.create_graph_index(
    'social', 'vertex', 'edge', 'C32', 1, 'creationdate', 'creationdate'
);
SET pgadj.enable_vm = on;
SELECT * FROM pgadj.bfs_vertex('social', 15, 5, 'BOTH', 1);
SELECT pgadj.last_scan();
```

pgadj.bfs_vertex 返回 neighbor、distance、vertex_value，默认取已覆盖列，起点不输出。第六个参数可以指定其他已存储的 bigint 属性，届时会回表。第七个可选参数可过滤边的最小属性值。纯拓扑继续使用 pgadj.bfs。

## 6　验收与复现

|阶段|新增分组|验证内容|
|---|---:|---|
|A 对象复用|3|1,102 次回表只初始化一次，全可见时零初始化，部分可见时按需回表|
|B NODE 布局|4|C32 和 W64 原始页、空值及边界、回滚和重建、非法列、仅覆盖顶点与崩溃恢复|
|C 查询投影|6|逐行值与顺序、起点与零跳、未覆盖列、边过滤、HOT 后重建、VACUUM、9,499 个终点跨批和小内存回退|
|D 遍历路径|2|按 pg_visibility 独立计算，部分可见图的批量与标量路径均为 434 次回表，重复切换 VM 并核对 9,501 个终点|
|E 非终点批量展开|2|两层连续宽前沿，C32 与 W64，VM 开关、边属性筛选、顺序、低内存逐点回退以及相同访问计数|

本轮另复跑 g3、g2、normal、vm、node、rxd、dense、f1、f2、f3 十套历史回归。F3 的可见性边界测试按两个方向合计核对 261,548 个块位置。仅该非计时用例用临时内存表空间放置无日志合成表。SF1 的业务 Heap 和索引均用磁盘目录。各阶段和计时实例正常停库后的 pg_checksums 错误数均为 0。

### 输入和计时

1. 纯图含 9,892 个 Person、180,623 条 KNOWS。混合图有 35,387 个点和 449,284 条边，额外包含兴趣、地点、工作和学习关系。两张图都只沿 KNOWS 遍历。G1、G2、G3、G4 依次为双向最多 1、2、3、5 跳，G5 为出向最多 8 跳。每项五个起点，按 VID 去重，不枚举路径。每图每组检查 3,369,458 个邻接项。这里是 LDBC 数据上的专项热测，未运行官方驱动和混合写入。
2. 两个 CPU 配额，固定 CPU 0、1，容器 8 GiB。PG 18.7、C32、128 MiB shared_buffers、8 MiB work_mem，关闭 JIT 和并行查询。Neo4j 页缓存 128 MiB、JVM Heap 512 MiB。两库的内存管理不同。Neo4j 复用 G3 归档下 neo0.json 和 neo1.json，检查 SHA-256、资源、图规模、25 组查询结果和属性和。未重复运行 Neo4j，无法消除跨时段调度差异。
3. G3 读取代码来自 571e377，与 G4 在同一后端由独立共享库运行，同用当前目录校验，G3 读取边覆盖的原格式。配对轮换执行，12 轮预热后取 16 轮。T 和普通拓扑 SQL 在每轮执行三次并取中位数，其他模式每轮一次。每个输入取主测轮次中位数，G1–G5 分别报告五个输入的均值，合计为 25 个中位数之和。区间使用相邻两轮为一块，4,000 次重采样。PG 组内配对，Block 独立重采样。
4. 完整主测 PostgreSQL 有 30,400 次正式调用，Block 复用 4,000 次。诊断循环的 shared_blks_read 与 Block 页缓存 faults 合计为 {misses()}。这两项计数不代表物理设备读次数，普通 SQL 未测硬件 I/O。PG 计时前后四个关系主键的 idx_scan 均无变化。每个输入对照终点与距离摘要，属性核对逐行输出和聚合和。
5. 在源码根目录运行 python3 tests/verify_g4.py 可离线核对全部结果和十个故意改错的样本。tests/g4/README.md 记录复现步骤，results/phaseC 保留第一轮未达标数据，results/phaseD 和 results/reverse 保存中间版与调换顺序后的独立记录。tests/g4/results 下的 summary.csv 含按查询划分的区间，seeds.csv 给出逐起点数据，targets.csv 是原始 5% 判定。
"""
for item in ('summary','crosscheck','diagnostics','targets','samples','space','seeds','acceptance','iterations'):
    shutil.copyfile(R/(item+'.csv'),OUT/(base+'-'+item+'.csv'))
(OUT/(base+'.md')).write_text(doc)
Path('../../docs/G4.md').write_text(doc)
body=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=doc.encode()).decode()
body=re.sub(r'<table[^>]*>',r'<div class="scroll"><table>',body).replace('</table>','</table></div>')
body=re.sub(r'<colgroup>.*?</colgroup>',r'',body,flags=re.S)
css=Path('../g1/report.py').read_text().split('css="""')[1].split('"""')[0]
css+=""".links{display:flex;gap:8px;flex-wrap:wrap}a{background:#e9f5f2;border-radius:6px;padding:6px 12px;font-size:14px}.links a:first-child{background:#006c61;color:white}pre{overflow:auto;padding:16px;color:#f6fbff;background:#173447;border-radius:5px}.old{color:#647882}.plot{grid-template-columns:62px auto}.bar{width:calc(100% - 64px)}.bar i{height:9px}td:not(:first-child),th:not(:first-child){text-align:right}code{overflow-wrap:anywhere}.scroll{overscroll-behavior-x:contain}.links{margin:1rem 0}.legend{color:#476275;font-size:13px}.bad{background:#fde9d4!important;color:#9c4004;font-weight:600}.pass{background:#e6f5eb!important;color:#00695b;font-weight:600}button{border:1px solid #94b6b9;cursor:pointer;background:#fff;color:#175451;font-size:14px;padding:4px 12px;border-radius:9px}button.active{background:#0b6e61;color:white}button:hover{border-color:#0b6e61}button:focus-visible{outline:3px solid #9daaca}.filters{margin-bottom:10px;display:flex;gap:7px;flex-wrap:wrap}section span{font-size:13px}"""
nav='<nav class="links">'+''.join(f'<a href="{base}{file}" download>{label}</a>' for file,label in [
    ('.zip','源码和原始数据'),('-summary.csv','逐项对比 CSV'),('-targets.csv','5% 验收明细'),('-space.csv','存储空间'),('.md','Markdown')])+'</nav>'
chart='<aside><div class="cap">服务端循环 · 每组 25 个输入合计，毫秒</div><div class="filters">'
for a in modes:
    chart+=f'<button type="button" data-mode="{a}" class="{"active" if a=="T" else ""}">{labels[a]}</button>'
chart+='</div>'
for a in modes:
    maximum=max(fv(get(g,a),key+'_ms') for g in gs for key in ['g3','g4','neo'])
    chart+=f'<div data-set="{a}" class="grid"'+(' style="display:none"' if a!='T' else '')+'>'
    for g in gs:
        chart+=f'<section><b>{names[g]}</b>'
        for tag,label,color in [('g3','G3','old'),('g4','G4','pg'),('neo','Block','neo')]:
            t=fv(get(g,a),tag+'_ms')
            chart+=f'<div class="plot"><span>{label}</span><div class="bar {color}"><i style="width:{100*t/maximum:.2f}%"></i>{t:,.2f}</div></div>'
        chart+='</section>'
    chart+='</div>'
chart+='<p class="legend">比较上一版与本版请看此图。点覆盖开关对照见第 2 节。</p></aside>'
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
page='<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-G4 · SF1 顶点回表和热点属性内联</title><style>'+css+'</style></head><body><main><header>PGADJ　/　SF1　·　POSTGRESQL 18.7　×　NEO4J BLOCK</header>'+body+'</main>'+script+'</body></html>'
(OUT/(base+'.html')).write_text(page)
print('report',len(doc),len(page))
