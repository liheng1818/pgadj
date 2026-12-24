"""Check raw evidence and build a portable report from the supplied files."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-K'
r=Path('results')
def read(path):return json.loads(Path(path).read_text())
s=read(r/'bench.json')
j=read("../j11/results/bench.json")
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
from cases import KEYS,D,B
from math import ceil
from itertools import product
aug=read(r/'aug.json')
assert all(aug['settings'][k]==v for k,v in s['settings'].items() if k!='label_index_bytes')
assert aug['settings']['label_index_bytes']>=s['settings']['label_index_bytes']
assert aug['query_sha256']==j['query_sha256']==s['query_sha256']
assert len(json.load(gzip.open(r/'aug-plans.json.gz')))==105
block=defaultdict(list)
for x in csv.DictReader(open('../i/results/block.csv')):
    if x['query'] not in keys:continue
    p=x['query'],int(x['case'])
    assert ans[p]==x['hash']
    block[p].append(int(x['ns'])/1e6)
series=[values(t,2) for t in (s,j,aug)]+[block]
assert all([len(e[p]) for e in series]==[7,7,7,3] for p in pairs)
def avg(group,k):
    return mean(median(group[k,i]) for i in range(5))
def ratio(x,y):
    return f'{(x/y-1)*100:+.1f}%'
def save(label,head,rows):
    with (out/(name+'-'+label+'.csv')).open('w',encoding='utf-8-sig') as f:
        w=csv.writer(f)
        w.writerow(head.split())
        w.writerows(rows)
def table(head,rows):
    def line(row):return '| '+' | '.join(f'{v:.3f}' if isinstance(v,float) else str(v) for v in row)+' |'
    return '\n'.join([line(head.split()),line(['---']*len(head.split())),*map(line,rows)])+'\n'
reads=[]
for k,t in zip(keys,titles):
    a,b,d,e=(avg(c,k) for c in series)
    reads.append([k,t,a,b,d,e,ratio(a,b),e/a])
save('reads','id query K_ms J11_ms K_aug_ms Neo4j_ms change_vs_J11 Neo_over_K',reads)
ar,jr,ur,nr=[mean(x[i] for x in reads) for i in range(2,6)]
pg,neo=[read(r/(e+'24.json')) for e in ('pg','neo')]
assert pg['sha']==neo['sha']==read(r/'prepared.json')['sha'] and pg['warm']==neo['warm']==2
assert neo['engine']=='block-block-1.1'
assert len(pg['samples'])==len(neo['samples'])==len(pg['counters'])==216
assert [(a,b,d) for a,b,c,d in pg['samples']]==[(a,b,d) for a,b,c,d in neo['samples']]
assert {(a,b) for a,b,c,d in pg['samples']}==set(product(KEYS,range(9)))
for (a,b,c,d),(aa,bb,wal,v) in zip(pg['samples'],pg['counters']):
    assert (a,b)==(aa,bb) and d==B.get(a,1)==v.get('vertices',v)['changed']
    if 'edges' in v:assert D[a]==v['edges']['changed']
wlabels=['Person 生日','Person IP','Person 创建时间','等长姓名','姓氏扩到 512 B','评论扩到 12 KiB',
         'LIKES 新增备注','KNOWS 时间','度 2，改 1 条','度 24，改 1 条','度 160，改 1 条','度 256，改 64 条',
         '度 2，删 1 条','度 24，删 1 条','度 160，删 1 条','150 → 90','12 → 2','1025 → 513',
         '删除孤点']+['级联删 '+str(d)+' 条边' for d in (2,16,80,160,1025)]
writes=[]
for k,t in zip(KEYS,wlabels):
    a,b=[[v[2]/1e6 for v in e['samples'] if v[0]==k and v[1]>=2] for e in (pg,neo)]
    vals=[(wal,v) for x,jj,wal,v in pg['counters'] if x==k and jj>=2]
    def tot(v,f):return sum(a[f] for a in v.values()) if 'edges' in v else v[f]
    hot=sum(tot(v,'hot') for _,v in vals)
    wa=median(w for w,v in vals)
    owners,arcs=(median(tot(v,m) for _,v in vals) for m in ('owners','scanned_arcs'))
    writes.append([k,t,median(a),median(b),median(b)/median(a),max(a),max(b),wa,hot,owners,arcs])
save('writes','id action K_ms Neo4j_ms Neo_over_K K_max_ms Neo4j_max_ms K_WAL_bytes K_HOT_rows_total K_owner_publications K_scanned_arcs',writes)
wc=sum(x[4]>1 for x in writes)
rc=sum(x[7]>1 for x in reads)
print('Mean read K, J11, K+, Block',ar,jr,ur,nr,'wins',rc,'writes',wc)
pgm,nm=[read(r/(e+'-mixed.json')) for e in ('pg','neo')]
assert len(pgm['runs'])==len(nm['runs'])==25
mixed=[]
def metrics(d,raw):
    times=sorted(v/1e6 for op,v in raw)
    return [round(len(raw)*1e9/d),*[times[ceil(len(times)*p)-1] for p in (.5,.95,.99)]]
for (n,p,d,raw),(m,q,e,alt) in zip(pgm['runs'],nm['runs']):
    assert n==m and p==q and len(raw)==len(alt)==n*100
    assert [v[0] for v in raw]==[v[0] for v in alt]
    a,b=metrics(d,raw),metrics(e,alt)
    mixed.append([n,p,a[0],b[0],a[0]/b[0],*a[1:],*b[1:]])
assert sum(len(t[3]) for t in pgm['runs'])==15500
save('mixed','clients profile K_tps Neo4j_tps K_over_Neo K_p50_ms K_p95_ms K_p99_ms Neo4j_p50_ms Neo4j_p95_ms Neo4j_p99_ms',mixed)
sizes=[]
for (n,a),(m,b) in zip(pgm['sizes'],nm['sizes']):
    assert n==m and len(a)==len(b)==6
    x,y=median(a[1:])/1e6,median(b[1:])/1e6
    sizes.append([n,x,y,y/x,round(n*1000/x),round(n*1000/y)])
assert [v[0] for v in sizes]==[1,10,100,1000,10000]
save('batches','rows K_ms Neo4j_ms Neo_over_K K_rows_s Neo4j_rows_s',sizes)
for f in ('writes','smoke','layers','mvcc','fault','recycle',''):
    assert 'Bad checksums:  0' in (r/('checksums'+('-'+f if f else '')+'.txt')).read_text()
for f,frag in [('bench','1050 answers'),('aug','1050 answers'),('recheck','VM off 40'),
               ('post','IN 268 owners'),('mvcc','waiting writer'),('fault','crash uncommitted'),
               ('smoke','covered and uncovered'),('layers','reclamation'),
               ('neo-mixed','PASS mixed neo 15500'),('pg-mixed','PASS mixed pg 15500')]:
    assert frag in (r/(f+'.log')).read_text(),f
tck=json.load(gzip.open(r/'language.json.gz'))
assert tck['counts']=={'pass':1042,'error':1050}
cost=read(r/'cost.json')
assert list(cost)==['base','100','1000','10000','compact'] and all(len(v)==14 for v in cost.values())
t=[median(v[3:])/1e6 for v in cost.values()]
print('Two-hop, by changed owner coverage',t)
footprint=[[label,*[x/1048576 for x in pg[key]]] for key,label in zip(('before','prepared','after'),('原库含预留','插入对照图后','216 次写入后'))]
slow=sorted(reads,key=lambda x:x[2]/x[3],reverse=True)
def wtable(start):
    return table('项目 操作 K毫秒 Block毫秒 倍数 WAL字节 HOT行 发布次数 扫描邻接', [x[:5]+x[7:] for x in writes[start:start+6]])
change='、'.join(x[0]+' '+x[6] for x in slow if x[2]>1.05*x[3]) or '零项'
md=f"""# pgadj 0.8-K ｜动态图写入与 SF1 验证

**单点更新有竞争力。批量属性更新、高度数顶点级联删除和高并发纯写是当前短板。** PostgreSQL 18 的两张 Heap 保存事实数据，NODE、Relationship XD 和 Dense 三个 Store 管理邻接。已改动的 NODE 槽还需要一张稀疏的 PostgreSQL 版本表和一个 Hash 索引。这笔开销计入下面的读写结果。

| 实验 | pgadj K | Neo4j Block | 观察 |
|---|---:|---:|---|
| 24 项更新与删除 | {wc} 项中位数更低 | {24-wc} 项中位数更低 | 两端本轮实测 |
| 删除带 1,025 条边的点 | {writes[-1][2]:.3f} ms | {writes[-1][3]:.3f} ms | pgadj 同一事务发布 1,027 次 |
| 一次更新 10,000 个点 | {sizes[-1][1]:.3f} ms | {sizes[-1][2]:.3f} ms | pgadj 耗时为 Block 的 {1/sizes[-1][3]:.2f} 倍 |
| 16 客户端纯写 | {mixed[-1][2]} TPS | {mixed[-1][3]} TPS | pgadj 对同图写入串行化 |
| 21 条查询等权均值 | {ar:.3f} ms | {nr:.3f} ms | Block 复用历史数据 |

这些是 SF1 数据上的实验，不构成 LDBC 官方认证或生产容量承诺。读、写分别统计，不将混合的计时协议合并为总分。

## 1　更新与删除

两库独立运行，分别提交 216 次。每项按同样的随机轮次顺序操作不同对象，前 2 轮预热，后 7 轮报告中位数。每次提交后检查影响行数和结果。每一行的倍数为 Block 时延除以 pgadj 时延，大于 1 代表 pgadj 更快。样本很少，接近 1 的差距不宜据此判定稳定优势。

**点属性更新**　实际 SF1 的 Person 和 Comment。生日、IP 的 7 次正式更新均触发 HOT，未发布新邻接记录。相同表上的创建时间和姓名需要维护索引。长文本并不保证能够内联。

{wtable(0)}
**边属性更新**　EU1、EU2 为 SF1 的 LIKES、KNOWS。EU3–EU6 用相同的星形子图控制度数。EU2 单条修改需要扫描的原有邻接中位数为 {writes[7][-1]:,} 条。当前按受影响顶点整体重排，更新成本会随端点度数变化。

{wtable(6)}
**删除边**　ED4、ED5 分别验证 Dense 降为 XD、XD 降为 Inline。ED6 保留 513 条边。每项检查 Heap、出方向度数和反方向的删除结果。

{wtable(12)}
**删除点**　VD1 为孤点，其余执行级联删除。该 API 先沿原生索引搜集并去重 EID，再在同一事务里删边和点。VD5、VD6 是当前落后的两项。

{wtable(18)}
WAL 字节为 pgadj 单次提交前后的实例 LSN 差值中位数，包含可能的整页镜像和后台活动。HOT 行是正式轮合计。发布次数指每次操作写入 NODE 版本的次数中位数，级联删除包含两次操作。扫描邻接只计重排时读取的旧邻接，不含预先收集待删边。两个系统的逐轮最大时延另见写入 CSV。

## 2　混合读写与批处理

16 个互不相连的中心点，每个客户端使用一个中心点和五条边。每格只有一轮，每客户端 100 笔自动提交事务。R100、R95、R80、R50、W100 的读、改点、删边、插边次数依次为 100/0/0/0、95/3/1/1、80/10/5/5、50/20/15/15、0/50/25/25。每库累计 15,500 笔，校验操作顺序、度数与影响行数。分位数使用全部客户端的单笔时延，单位为毫秒。

{table('客户端 负载 K吞吐 Block吞吐 吞吐比 K-P95 Block-P95 K-P99 Block-P99', [x[:5]+[x[6],x[9],x[7],x[10]] for x in mixed])}
吞吐按并发区间中最早的开始和最晚的结束计算，单位 TPS。16 客户端 R95 的 P99 为 {mixed[-4][7]:.2f} 和 {mixed[-4][10]:.2f} ms。平均吞吐优势不能说明尾延迟更低。短时单轮对驱动预热、调度和检查点敏感。

**单事务统一修改创建时间**　每个批量预热 1 次，再提交 5 次，取中位数。pgadj 使用 VID 数组，Block 使用 UNWIND 和带索引的业务键。两端均复核最终属性值。

{table('点数 K毫秒 Block毫秒 时延倍数 K行每秒 Block行每秒',sizes)}
当前每个需要新版本的顶点都单独执行版本表写入。优先改成一次分组生成并批量发布，随后再评估缩小写锁范围，分别观察 1,000 和 10,000 行时延、16 客户端 P99 与并发正确性。

## 3　SF1 静态 21 条只读热测

每条 5 组参数，pgadj 先 3 轮预热再跑 7 轮。每组取中位数后对参数等权平均，单位毫秒。两个 pgadj 数据集各检查 105 个原生执行计划与 1,050 份结果。各行的 K 与 J11 为跨次运行，变化为 K 相对 J11 的时延变化。K+ 表示插入隔离子图后按同样顺序查询原图。Block 为已校验结果摘要的历史 3 轮，来源是 33 项混排。

{table('编号 查询 K J11 K+ Block 变化 Block/K', reads)}
K、J11、K+ 的均值分别为 {ar:.3f}、{jr:.3f}、{ur:.3f} ms。K 相对 J11 变化 {ratio(ar,jr)}。单项回退超过 5% 的查询为{change}。K 有 {rc} 项低于历史 Block 时延。J11 和 K 的预留容量、数据库实例及运行时刻不同，不能将差值直接归因于存储层。

## 4　改动顶点对遍历的影响

K+ 只反映库里存在新版本时读取原有数据的代价。额外用一个独立图固定两跳查询和 20,000 条路径，逐步修改 10,000 个中间点的属性。每档先对两个 Heap 和版本表做 VACUUM ANALYZE，预热 3 轮，再取 11 轮中位数。压实后业务属性保留，索引重建清除版本标记。

{table('中间点有版本 时延毫秒 相对初始',[[v,a,ratio(a,t[0])] for v,a in zip(('0%','1%','10%','100%','压实后'),t)])}
全部中间点都走版本表的场景用时为基线的 {t[3]/t[0]:.2f} 倍。这个实验把中间点集中在一段连续 VID 上，查询只做拓扑计数。结果反映了版本查找和物理局部性的合计影响，不能当作所有 SF1 查询的增幅。

## 5　磁盘空间和一致性

单位为 MiB。前三列是三个 Store 主文件的逻辑长度，其他列计入对应表的普通索引和附属关系。采用 C32、8 KiB 页，预留最大 VID 3,220,199。表中未计 WAL、临时空间和数据库目录的其他文件。

{table('时点 NODE XD Dense 版本表 点表 边表',footprint)}
插入的独立子图含 28,026 个顶点和 27,882 条边。可见性由 Heap MVCC 提供，未改槽继续按 VID 定位。被标记的槽按 VID 探测 Hash 并校验图代和 VID。旧快照仍可访问不可变的旧邻接。VACUUM 能回收版本表死元组，清除旧邻接和残留标记需要显式重建。

- 已验证写事务回滚、保存点、旧快照、等待中的第二个写者、非法端点、未删边的点删除、平行边、自环、变长值以及崩溃恢复。
- 插入后 IC6 和 IC9 曾因回表对象生命周期过短导致后端崩溃。将对象归属改为读取语句后，两条查询在 VM 开关两种模式共通过 80 次附加结果核对。正常热测始终开启 VM。
- LIKES 与 KNOWS 共用时间字段时，非覆盖类型一度错误携带了属性值，已修正并新增跨类型测试。失败的试跑没有计入结果。
- 完成写入和混合测试后重启并 VACUUM，检验 3,219,896 个点、17,267,188 条边的总数。抽取 268 个顶点，将 30,684 条出邻接、56,487 条入邻接逐条与 Heap 对照。两套 SF1 临时实例离线页校验均为 0 个错误。

## 6　测试口径和交付范围

两库依次在同一台主机运行，绑定 CPU 0 和 1，实例限 2 CPU、8 GiB。PostgreSQL 18.7 开 1 GiB shared_buffers、32 MiB work_mem、fsync 与同步提交，关闭 JIT 和查询并行。Neo4j Community 2026.11.0 使用 block-block-1.1，页缓存和 Java 堆上限各 1 GiB。两端数据文件落盘，建库时用内存临时区。缓存和内存管理不同。

写入在两端都先准备对象标识，计时包括客户端调用、数据库执行、提交与取回结果，排除标识准备和提交后核对。pgadj 用本地 Unix 套接字、VID/EID 唯一索引和 SQL 管理 API，Block 通过本地 Bolt 调用 Cypher，24 项用预先解析的 elementId 并校验执行计划。混合负载使用 pgadj 原生展开与语句接口，Block 使用有索引的业务键。连接协议、查询入口和键定位不同，这些数字包含相应开销。两库的写入用例摘要为 `{pg['sha']}`。

本轮还使用 PGXS 重新编译，复跑 J10 与 J11 回归。沿用的 openCypher TCK 值比较共执行 2,092 例，1,042 例结果相符，1,050 例报错，另有 1,805 例未执行，和 J11 一致。上述 SF1 结果不能代表完整 Cypher 支持。

K1–K10 实现受控增量维护。写入要求管理员和 READ COMMITTED，同图写事务按图名排队。普通 SQL 直接改受管表仍受保护。Cypher 支持原有只读子集，尚无 SET、CREATE 或 DELETE 前端。当前不支持在线回收旧邻接页、无锁扩容、任意并发多写或完整 TCK。详见源码包内 tests/k/README.md。
"""
(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与原始样本'),('.md','Markdown'),('-writes.csv','写入 24 项'),('-reads.csv','读取 21 项'),('-mixed.csv','并发 25 组'),('-batches.csv','批量更新')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-K ｜ 动态图与 SF1</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　K1–K10</header><nav>{nav}</nav>{body}</main></html>')
