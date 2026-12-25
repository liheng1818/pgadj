"""Reproduce tables and verify version, parameters, row counts and sample alignment."""
import csv,gzip,hashlib,json,math,sys,subprocess
from pathlib import Path
from statistics import median,geometric_mean
from itertools import product
from collections import defaultdict
assert __debug__
r=Path("results")
old=Path('../l3/results')
k=Path("../k/results")
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-L4'
def read(path):return json.loads(path.read_text())
def save(tag,header,rows):
    with (out/(name+'-'+tag+'.csv')).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f)
        w.writerow(header.split())
        w.writerows(rows)
def table(head,rows):
    def string(x):return f'{x:.3f}' if isinstance(x,float) else str(x)
    def line(row):return '| '+' | '.join(map(string,row))+' |'
    return '\n'.join([line(head.split()),line(['---']+['---:']*(len(head.split())-1)),*[line(x) for x in rows]])
def pct(a,b):return f'{(b/a-1)*100:+.1f}%'
def p95(v):return sorted(v)[math.ceil(.95*len(v))-1]
def cols(items):
    a,b,c=map(median,items)
    return [a,b,c,pct(a,b),b/c]
def aligned(raw,fn):
    for i in range(1,3):assert list(map(fn,raw[i]))==list(map(fn,raw[0]))
vers=['L3','L4','Block']
keys=[p+str(n) for p in ('VU','EU','ED','VD') for n in range(1,7)]
labels=['Person 生日','Person IP','Person 创建时间','等长姓名','姓氏扩至 512 B','评论改为 12 KiB',
        'LIKES 新增备注','KNOWS 时间','度 2 改 1 边','度 24 改 1 边','度 160 改 1 边','度 256 改 64 边',
        '度 2 删 1 边','度 24 删 1 边','度 160 删 1 边','150 → 90','12 → 2','1025 → 513',
        '删除孤点']+['级联删 '+str(d)+' 条边' for d in (2,16,80,160,1025)]
for base in (r,old):
    assert 'Verified 31 source hashes' in (base/'source.log').read_text()
    assert 'Bad checksums:  0' in (base/'checksums.txt').read_text()
    assert 'PASS after recovery IN' in (base/'post.log').read_text()
for key in ('edge','vertex','rxd','dense'):assert read(old/'storage.json')[key]==read(r/'storage.json')[key]
assert (r/'post.log').read_text()==(old/'post.log').read_text()
for base in (r,k):
    txt=(base/'neo-check.log').read_text()
    assert '2026.11.0' in txt and 'block-block-1.1' in txt and 'PASS 3181724' in txt
for source,h in read(r/'versions.json')['source'].items():
    assert hashlib.sha256((Path('../..')/source).read_bytes()).hexdigest()==h
raw=[]
main=[read(old/'pg24.json'),read(r/'pg24.json'),read(k/'neo24.json')]
assert all(e['sha']==main[0]['sha'] and e['warm']==2 and len(e['samples'])==216 for e in main)
assert main[2]['engine']=='block-block-1.1'
aligned([e['samples'] for e in main],lambda x:(x[0],x[1],x[3]))
assert set((a,b) for a,b,c,d in main[0]['samples'])==set(product(keys,range(9)))
counters=defaultdict(list)
def tot(v,f):return sum(a[f] for a in v.values()) if 'edges' in v else v[f]
for version,data in zip(vers,main):
    if version!='Block':assert len(data['counters'])==216
    for i,(op,j,t,n) in enumerate(data['samples']):
        metric=[]
        if version!='Block':
            x,y,wal,v=data['counters'][i]
            assert (op,j,n)==(x,y,v.get('vertices',v)['changed'])
            metric=[wal,tot(v,'scanned_arcs'),tot(v,'hot'),tot(v,'owners')]
            if j>=2:counters[op,version].append(metric)
        raw.append(['sf1',version,op,j,j<2,n,t,*metric])
writes=[]
for op,label in zip(keys,labels):
    values=[[t/1e6 for x,j,t,n in data['samples'] if x==op and j>=2] for data in main]
    metrics=[[median(z) for z in zip(*counters[op,v])] for v in vers[:2]]
    writes.append([op,label,*cols(values),*[max(v) for v in values],*metrics[0],*metrics[1]])
def stats(row):return row[:7]
sf=[stats(x) for x in writes]
lookup={x[0]:x for x in writes}
faster=sum(x[3]<x[4] for x in sf)
improved=sum(x[3]<x[2] for x in sf)
gm=geometric_mean(x[3]/x[2] for x in sf)
print('faster vs L3, Block',improved,faster,'geomean ratio',gm)
for op in ('EU2','ED6','VD6'):print(lookup[op])
inserts=[read(old/'pg-insert.json'),read(r/'pg-insert.json'),read(old/'neo-insert.json')]
aligned(inserts,lambda a:a[:2])
assert all(len(t)==82 for t in inserts)
ii=[]
for op,label in [('VI','插入点'),('EI','插入边')]:
    times=[]
    for version,data in zip(vers,inserts):
        v=[]
        for x,j,ns in data:
            if x==op:
                if j>10:v.append(ns/1e6)
                raw.append(['insert',version,op,j,j<=10,1,ns])
        assert len(v)==31
        times.append(v)
    ii.append([op,label,*cols(times)])
mix=[read(old/'pg-mixed.json'),read(r/'pg-mixed.json'),read(k/'neo-mixed.json')]
aligned([m['runs'] for m in mix],lambda x:(x[0],x[1],[o for o,t in x[3]]))
assert all(len(m['runs'])==25 and sum(len(x[3]) for x in m['runs'])==15500 for m in mix)
mt=[]
for runs in zip(*(m['runs'] for m in mix)):
    nw,pr=runs[0][:2]
    qps=[len(d)*1e9/t for _,_,t,d in runs]
    mt.append([nw,pr,*map(round,qps),pct(*qps[:2]),*[p95([v/1e6 for op,v in d]) for _,_,_,d in runs]])
bt=[]
assert all([q[0] for q in m['sizes']]==[1,10,100,1000,10000] for m in mix)
for data in zip(*(m['sizes'] for m in mix)):
    n=data[0][0]
    for version,(size,values) in zip(vers,data):
        assert size==n and len(values)==6
        for j,t in enumerate(values):raw.append(['batch',version,'B'+str(n),j,j==0,n,t])
    bt.append(['B'+str(n),'改点属性',*cols([[v/1e6 for v in values[1:]] for _,values in data])])
print('batch',bt)
ld=[read(r/(engine+'-ldbc.json')) for engine in ('pg','neo')]
assert [len(x) for x in ld]==[260,260]
assert [[*x[:3],*x[4:]] for x in ld[0]]==[[*x[:3],*x[4:]] for x in ld[1]]
assert [x[:3]+[x[4]] for x in ld[0][:26]]==[x[:3]+[x[4]] for x in read(old/'pg-ldbc.json')]
lnames=['个人','帖子点赞','评论点赞','论坛','论坛成员','帖子','评论','好友关系']
ldrows=[]
states=[]
for v,series in zip(vers[1:],ld):
    for i,row in enumerate(series):
        op,n,m,t,h,ret,j=row
        assert i//26==j
        kind='update' if op[0]=='U' else 'delete'
        path=Path('../l3/queries')/f'interactive-{kind}-{op[1]}.cypher'
        assert h==hashlib.sha256(path.read_bytes()).hexdigest()
        raw.append(['cypher',v,op,j,j<3,n+m,t,None,None,None,None,i%26+1,n,m,ret,h])
for op in [x+str(j) for x in ['U','D'] for j in range(1,9)]:
    i=next(i for i,x in enumerate(ld[0]) if x[0]==op)
    _,n,m,_,_,ret,_=ld[0][i]
    ts=[[series[i+26*j][3]/1e6 for j in range(3,10)] for series in ld]
    a,b=map(median,ts)
    ldrows.append([op,lnames[int(op[1])-1],n,m,'—' if ret is None else ret,a,b,a/b])
    states.append([op,lnames[int(op[1])-1],None,a,b,None,a/b,None,max(ts[0]),max(ts[1])])
positions=[]
for i,(name0,vertices,edges,*rest) in enumerate(ld[0][:26]):
    times=[[ds[i+26*j][3]/1e6 for j in range(3,10)] for ds in ld]
    positions.append([i+1,name0,vertices,edges,*map(median,times),*map(max,times)])
whole=[[sum(x[3] for x in s if x[6]==j)/1e6 for j in range(3,10)] for s in ld]
print('Cypher',ldrows,'total medians',*map(median,whole))
save('summary','test description L3_ms L4_ms Neo4j_ms change_vs_L3 L4_over_Neo L3_max_ms L4_max_ms Neo4j_max_ms L3_WAL_bytes L3_arcs L3_HOT L3_owners L4_WAL_bytes L4_arcs L4_HOT L4_owners',
     [row+['']*(18-len(row)) for row in writes+ii+bt+states])
save('mixed','clients load L3_tps L4_tps Neo4j_tps tps_change L3_p95_ms L4_p95_ms Neo4j_p95_ms',mt)

def same_transactions(base):
    x=read(base/'pg-ldbc.json')
    assert [a[:3]+a[4:] for a in x]==[a[:3]+a[4:] for a in ld[1]]
def crossover(base,tag):
    groups=defaultdict(list)
    for idx,ver in enumerate(['L4','L3','L3','L4']):
        rows=read(base/f'cross-{idx}.json')
        assert len(rows)==10
        for j,(version,i,k0,t,wal,cp,owners,hot) in enumerate(rows):
            assert (version,i,k0,owners)==(ver,idx,j,10000)
            if k0>=3:groups[ver].append((t/1e6,wal))
            raw.append([tag+'-cross',ver,'B10000',j,j<3,10000,t,wal,None,hot,owners,idx+1])
    return [median(x[0] for x in groups[v]) for v in vers[:2]]+[int(median(x[1] for x in groups[v])) for v in vers[:2]]
def tck(path):
    return [(item['id'],item['status']) for item in json.load(gzip.open(path))['results']]
assert tck(r/'language.json.gz')==tck('../j11/results/language.json.gz')
for mode in ('smoke','layers','mvcc','fault','snapshot','fields','coverage','mixed','wide','granular','rebind','retained',
             'dense','deep','cascade','batch','hub','durable','writes','local','parallel','reclaim'):
    assert 'Bad checksums:  0' in (r/('checksums-'+mode+'.txt')).read_text()
    assert (r/(mode+'.log')).stat().st_size
for mode,ok in [('local','paired direct leaf'),('writes','original statement hashes'),
                ('reclaim','32 replacements'),('reclaim','allocation after crash'),('parallel','UNWIND 10,000')]:
    assert ok in (r/(mode+'.log')).read_text()
history=[]
for base,title in [(r/'first','首轮'),(r,'最终轮')]:
    same_transactions(base)
    mixed=read(base/'pg-mixed.json')
    samples=read(base/'pg24.json')
    assert samples['sha']==main[0]['sha'] and len(samples['samples'])==216
    clients,profile,duration,d=mixed['runs'][-1]
    assert clients==16 and profile=='W100' and len(d)==1600
    def timing(op):return median(t/1e6 for x,j,t,n in samples['samples'] if x==op and j>=2)
    history.append([title,round(len(d)*1e9/duration),median(mixed['sizes'][-1][1][1:])/1e6,
                    timing('EU5'),timing('EU6'),*crossover(base,title)])
save('samples','suite version operation round warmup affected ns WAL_bytes probes HOT owners step vertices edges returned sha256',[v+['']*(16-len(v)) for v in raw])
qfast=sum(x[5]<x[6] for x in ldrows)
point=bt[-1]
a1,b1=history[0][5:7]
a2,b2=history[1][5:7]
cw=mt[-1]
h1,h2=map(median,whole)
eu,eu6=lookup['EU5'],lookup['EU6']
details=[]
for op in ['EU2','EU5','EU6','ED3','ED4','ED6','VD6']:
    row=lookup[op]
    details.append([op,row[11],row[15],row[10],row[14],row[5]])
assert 'PASS' in (r/'reclaim.log').read_text()
assert 'PASS shared leaf' in (r/'local.log').read_text()
assert 'PASS 9 D1' in (r/'pg-write.log').read_text()
assert 'PASS 9 D1' in (r/'neo-write.log').read_text()
assert all('Bad checksums:  0' in (folder/'checksums.txt').read_text() for folder in (r,r/'first'))
labels0='编号 操作 L3毫秒 L4毫秒 Block毫秒 L4相对L3 L4/Block'
md=f"""# pgadj 0.8-L4　SF1 写入对比

PostgreSQL 18.7　·　Neo4j Community 2026.11.0 Block　·　磁盘热测　·　单机实验

## 1　结论

- **原文 Cypher**　两库各执行 260 笔，16 个模板的指定样本中 L4 有 {qfast} 项中位延迟更低。每轮 26 笔数据库调用耗时之和的中位数为 pgadj {h1:.2f} ms、Block {h2:.2f} ms，相对 Block 变化 {pct(h2,h1)}。包含提交，不含结果核验。仅测试选定写查询。
- **并发**　16 客户端纯写为 L3 {cw[2]}、L4 {cw[3]}、Block {cw[4]} TPS。L4 相对 L3 {cw[5]}，客户请求 P95 从 {cw[6]:.2f} 变为 {cw[7]:.2f} ms。此项使用受管写 API，客户端分别写自己的子图。复杂 Cypher 事务仍有图级串行部分。
- **万点更新**　混合负载结束后测得 {point[3]:.2f} ms，L3 {point[2]:.2f} ms，Block {point[4]:.2f} ms。相同实例独立复测 L3 {a2:.2f} ms、L4 {b2:.2f} ms，变化 {pct(a2,b2)}。混合负载后的波动需要单独看。
- **Dense**　EU5 从 {eu[2]:.3f} 到 {eu[3]:.3f} ms，EU6 从 {eu6[2]:.3f} 到 {eu6[3]:.3f} ms。24 项存储操作中 {improved} 项快于 L3，等权几何平均耗时变化 {(gm-1)*100:+.1f}%。{faster} 项快于复用的 Block 样本。

## 2　同一条 Cypher，逐条比较

{table('模板 对象 点变更 边变更 返回计数 L4毫秒 Block毫秒 L4/Block',ldrows)}

本表最后一列小于 1 表示 L4 更快。每轮 26 个有顺序依赖的操作。取每个模板在本轮第一次出现的位置，预热 3 轮，正式 7 轮，避免把帖子回复与评论回复等不同参数混在一起。其余出现位置也执行和校验，详见原始样本。D1 的返回值统计匹配行数，删除计数按唯一实体计算。

两端均直接接收 [LDBC SNB Interactive v2 官方查询](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/tree/cf9eb70be5016f05da0d81944a1c8892c85ebfe5/cypher/queries) 的原始字符串，按 SHA-256 比对。Neo4j 通过 Bolt 执行。pgadj 使用 SQL 包装的 pgadj.cypher_write，C 前端、图计划和执行器负责匹配、表达式、作用域与写入，受管 SPI DML 负责修改 Heap。L3 采用等价 SQL，故只核对变更行为，不将其单次耗时填入本表。

U1–U8 为新增点边，现有属性的更新见 VU、EU 与 B 系列。测试使用确定性的短线程，连接到真实 SF1 原有对象。逐笔核对变更点边数、返回计数、测试对象集合、已检查的出边与属性。pgadj 还核验堆中对应关系与反向邻接。未逐属性比对全库，未运行标准驱动或计分。

### 完整的 26 个位置

{table('位置 模板 点 边 L4中位/ms Block中位/ms L4最大/ms Block最大/ms',positions)}

U7r 复用 U7 原文，以评论为回复目标。U7 的首个位置和 U7r 不合并。每个位置列出 7 次正式样本的中位数及最大值，最大值仅用于检查长尾。相同模板的参数和图状态随步骤变化，不能把首个位置的结果外推到所有调用。

## 3　重点负载及两轮稳定性

{table('L4版本 W100×16/TPS 万点/ms EU5/ms EU6/ms 对照L3/ms 对照L4/ms L3记录WAL/B L4记录WAL/B',history)}

首轮明确保留混合负载后 324.46 ms 的异常样本。最终轮加上密集改动的单向游标和双向共页处理，并从空库重新导入。两轮使用同一批量更新实现。环境波动和写入历史均会影响结果，不能把轮次间的全部差异归因于叶页算法。

独立对照按 L4、L3、L3、L4 交替使用同一 SF1 实例，切换前停库，校验二进制指纹。仅在兼容的测试实例上重测已有顶点属性路径。每段启动后先对顶点表执行 VACUUM 和 CHECKPOINT，热身 3 次、正式 7 次，每版本共 14 个正式样本。每批提交后核对变更数，每段前后逐点核对 10,000 个可见 TID。首轮变化 {pct(a1,b1)}，最终轮变化 {pct(a2,b2)}。未把隔离结果与历史 Block 样本直接排名。WAL 为对应时段全实例 LSN 增量的中位数。

{table(labels0,bt)}

常规批量测试紧跟 25 组混合事务，每档预热 1 次、正式 5 次。同批只修改一列，使用相同值。连续 VID 经过逐项校验后可用范围扫描。普通索引维护、Heap 多版本和 TID 日志都保留。小图还额外验证了纯 Cypher UNWIND 10,000 点并逐一核对 TID。

## 4　并发写与混合负载

{table('客户端 负载 L3/TPS L4/TPS Block/TPS L4变化 L3/P95 L4/P95 Block/P95',mt)}

每个组合运行一次，每个客户端 100 笔事务。R100、R95、R80、R50、W100 的读/改点/删边/插边占比依次是 100/0/0/0、95/3/1/1、80/10/5/5、50/20/15/15、0/50/25/25。每库 15,500 次。P95 单位为毫秒。16 客户端结果不能推断单个热点的扩展性。SQL 属性和边操作通过 pgadj.mutate 执行。原文 Cypher 的竞争正确性另外用两连接测试，未把此 TPS 标作 Cypher 吞吐。

## 5　存储接口对照

{table(labels0,ii+sf)}

本节和批量表最后一列小于 1 表示 L4 更快。独立点边插入各热身 10 次、正式 31 次，含 PostgreSQL 临时表准备。其余 24 项每项 9 组独立参数，前 2 组预热，报告 7 组中位数。VU、EU、ED、VD 分别表示点属性修改、边属性修改、删边和删点。PostgreSQL 使用受管操作，Neo4j 使用对应的 Cypher。数据相同，接口和运行日期不同，不代表单独存储引擎的耗时。

{table('编号 L3检查量 L4检查量 L3记录WAL/B L4记录WAL/B 延迟变化',details)}

检查量为 scanned_arcs 计数器，合并正反向端点。整页解码计条数，编码列查找计探测次数。它不等于磁盘 I/O，也不代表不重复的边数。对共页双向边一次归并两段有序键。对普通单页的稀疏更新使用二分，密集更新沿有序列推进。跨页大批次、降级和部分结构转换仍允许按端点重建。

## 6　存储和事务边界

- 仍为两个 Heap 和三个 Store。为新增点额外预留 1,000 个 VID 槽位，NODE 多出 {read(r/'storage.json')['node']-read(old/'storage.json')['node']:,} 字节。两个 Heap、XD 与 Dense 的初建大小和 L3 相同。退役队列和 ID 高水位是关系元数据。
- 小图验证旧快照存活时四轮替换分配四个新页，水位推进后验证回滚及连续 32 次替换，Dense 文件保持 630,784 字节。模拟已提交写入后崩溃、未提交写入执行检查点后崩溃，再启动验证值、TID、可见路由和下一次复用。只复用从可见路由退役并满足 PostgreSQL 全局可见性判定的 Dense 叶页。未实现整个索引文件的自动缩容，历史分支、目录、XD、TID 历史仍需显式压实。热备回放安全尚未验证。
- 旧快照、SAVEPOINT、事务中止、VACUUM 和本地 WAL 恢复均有独立测试。重启与 VACUUM 后比对 268 个端点、出向 30,684 条与入向 56,487 条邻接。更广的既有 2,092 条语言探针中 1,042 条相符，1,050 条报错，逐项状态与 J11 一致。36 个选定 TCK 用例通过。完整写语法、复杂 MERGE、任意多标签与生产级并发仍未覆盖。

## 7　优先保留的问题

1. 万点更新仍为 Block 的 {point[3]/point[4]:.2f} 倍，两个独立对照中的 WAL 增量都没有明显下降。优先分解普通索引、Heap、TID 日志和检查点开销，复跑多轮同序混合写。现有样本不能给出回退的唯一原因。
2. D1 需要检验重复匹配时同一 VID 的多次邻接读取。预先按实体去重可以减少工作量，但必须保留原始投影的 15 行计数。EU6 仍有相邻端点逐项发布和日志开销。
3. 跨叶修改、长期回收和复杂写入并发尚待扩展。需要在长事务、共享热点、热备回放以及持续写入中分别验收。

## 8　复现条件

31 份输入，SF1 基图 3,181,724 个点、17,256,038 条边。24 项存储测试额外加载 28,026 个顶点和 27,882 条边，并发测试另加独立对象。两库分开运行，使用 2 个 CPU、8 GiB 环境，数据库和日志落盘。PostgreSQL shared_buffers 与 Block page cache 各 1 GiB。Neo4j JVM 堆上限 1 GiB，PG work_mem 为 32 MiB。导入和构建排序允许使用内存临时目录。本轮不测冷读。

两轮 pgadj 的机器可读数据分别保存在 tests/l4/results/first 与 tests/l4/results。官方查询重新加载 Neo4j Block 并执行 10 轮。存储、混合与批量对照复用 tests/k/results 的 Block 原始样本，插入复用 tests/l3/results。以同一脚本的输入指纹、次序、每次变更数和负载序列校验可比性。源码包包含补丁、验收脚本、查询模板、逐笔记录及 SHA256SUMS。
"""

(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与样本'),('.md','Markdown'),('-summary.csv','写入明细'),('-mixed.csv','混合负载'),('-samples.csv','原始样本')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-L4 ｜ SF1 写入和 Neo4j Block</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　0.8-L4 · SF1</header><nav>{nav}</nav>{body}</main></html>')
