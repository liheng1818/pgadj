"""Reproduce tables and verify version, parameters, row counts and sample alignment."""
import csv,gzip,hashlib,json,math,sys,subprocess
from pathlib import Path
from statistics import median,geometric_mean
from itertools import product
from collections import defaultdict
assert __debug__
r=Path("results")
old=r/"L2"
k=Path("../k/results")
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-L3'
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
    return [a,b,c,pct(a,b),c/b]
def aligned(raw,fn):
    for i in range(1,3):assert list(map(fn,raw[i]))==list(map(fn,raw[0]))
vers=['L2','L3','Block']
keys=[p+str(n) for p in ('VU','EU','ED','VD') for n in range(1,7)]
labels=['Person 生日','Person IP','Person 创建时间','等长姓名','姓氏扩至 512 B','评论改为 12 KiB',
        'LIKES 新增备注','KNOWS 时间','度 2 改 1 边','度 24 改 1 边','度 160 改 1 边','度 256 改 64 边',
        '度 2 删 1 边','度 24 删 1 边','度 160 删 1 边','150 → 90','12 → 2','1025 → 513',
        '删除孤点']+['级联删 '+str(d)+' 条边' for d in (2,16,80,160,1025)]
for base in (r,old):
    assert 'Verified 31 source hashes' in (base/'source.log').read_text()
    assert 'Bad checksums:  0' in (base/'checksums.txt').read_text()
    assert 'PASS after recovery IN' in (base/'post.log').read_text()
assert read(old/'storage.json')==read(r/'storage.json')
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
print('faster vs L2, Block',improved,faster,'geomean ratio',gm)
for op in ('EU2','ED6','VD6'):print(lookup[op])
inserts=[read(old/'pg-insert.json'),read(r/'pg-insert.json'),read(r/'neo-insert.json')]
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
control=Path('control/results')
cc=[read(control/f) for f in ('L2.json','pgstage.json','neo.json')]
assert all(d['ok'] and d['vertices']==71966 and d['edges']==61761 and len(d['trials'])==570 for d in cc)
aligned([d['trials'] for d in cc],lambda x:x[:3]+x[4:])
assert 'Bad checksums:  0' in (control/'checksums-dml.txt').read_text()
ct=[]
names=['插点','插边','改点','改边','删边','删孤点']+['级联删除']*4+['批量改点']*5
for title,op in zip(names,dict.fromkeys(t[0] for t in cc[0]['trials'])):
    v=[]
    for version,d in zip(vers,cc):
        times=[]
        for x,j,w,t,n,i in d['trials']:
            if x!=op:continue
            raw.append(['control',version,op,j,w,n,t])
            if not w:times.append(t/1e6)
        v.append(times)
    ct.append([op,title,*cols(v)])
assert len(ct)==15
print('control',ct[9],ct[-1])
ld=[read(old/'pg-ldbc.json'),read(r/'pg-ldbc.json'),read(r/'neo-ldbc.json')]
aligned(ld,lambda x:x[:3]+x[4:])
assert all(len(d)==26 for d in ld)
seen=set()
ldrows=[]
lnames=['个人','帖子点赞','评论点赞','论坛','论坛成员','帖子','评论','好友关系']
for j,trials in enumerate(zip(*ld)):
    x,n,m,_,sha=trials[0]
    key=x[:2]
    kind='update' if x[0]=='U' else 'delete'
    path=Path('queries')/f'interactive-{kind}-{x[1]}.cypher'
    assert hashlib.sha256(path.read_text().encode()).hexdigest()==sha
    for version,z in zip(vers,trials):raw.append(['ldbc-check',version,x,j,False,n+m,z[3]])
    if key not in seen:ldrows.append([key,lnames[int(x[1])-1],n,m,'通过','通过','通过'])
    seen.add(key)
assert len(seen)==16
print('v2',len(seen),sum(x[1] for x in ld[0]),sum(x[2] for x in ld[0]))
ldrows.sort(key=lambda x:(x[0][0]!='U',x[0][1]))
save('summary','test description L2_ms L3_ms Neo4j_ms change_vs_L2 Neo_over_L3 L2_max_ms L3_max_ms Neo4j_max_ms L2_WAL_bytes L2_arcs L2_HOT L2_owners L3_WAL_bytes L3_arcs L3_HOT L3_owners',
     [row+['']*(18-len(row)) for row in writes+ii+bt]+[['control_'+row[0],*row[1:]]+['']*11 for row in ct])
save('mixed','clients load L2_tps L3_tps Neo4j_tps tps_change L2_p95_ms L3_p95_ms Neo4j_p95_ms',mt)
save('samples','suite version operation round warmup affected ns WAL_bytes arcs HOT owners',[v+['']*(11-len(v)) for v in raw])
def tck(path):
    return [(item['id'],item['status']) for item in json.load(gzip.open(path))['results']]
assert tck(r/'language.json.gz')==tck('../j11/results/language.json.gz')
for mode in ('smoke','layers','mvcc','fault','snapshot','fields','coverage','mixed','wide','granular','rebind','retained'):
    assert 'Bad checksums:  0' in (r/('checksums-'+mode+'.txt')).read_text()
for f in ('dense','deep','cascade','batch','hub','durable'):
    assert 'PASS' in (r/(f+'.log')).read_text()
    assert 'Bad checksums:  0' in (r/('checksums-'+f+'.txt')).read_text()
head='编号 操作 L2 L3 Block L3相对L2 Block/L3'
eu=lookup['EU2']
vd=lookup['VD6']
evidence=[[x[0],x[11],x[15],x[10],x[14],x[13],x[17]] for x in writes if x[0] in ('EU2','EU5','EU6','ED3','ED6','VD5','VD6')]

first=read(r/'pre/pg24.json')
trial=read(r/'pre/pg-mixed.json')
aligned([e['samples'] for e in [main[0],first,main[1]]],lambda x:(x[0],x[1],x[3]))
again=[]
for x in writes+bt:
    if x[0][0]=='B':
        prev=median(dict(trial['sizes'])[int(x[0][1:])][1:])/1e6
    else:
        prev=median(t/1e6 for op,i,t,n in first['samples'] if op==x[0] and i>=2)
    again.append([x[0],x[2],prev,x[3],x[4]])

assert first['sha']==main[0]['sha']
prearc=median(x[3]['scanned_arcs'] for x in first['counters'] if x[0]=='EU2' and x[1]>=2)
pret=median(x[2] for x in first['samples'] if x[0]=='EU2' and x[1]>=2)/1e6
worse='、'.join(f'{x[0]}（{x[5]}）' for x in sf if x[3]>x[2]) or '无'
vs='、'.join(x[0] for x in sf if x[3]>=x[4]) or '无'
short=[sf[7],sf[11],sf[17],sf[-1],bt[3],bt[4]]
def ratio(x):return f'{x[3]/x[4]:.2f}'
md=f"""# pgadj 0.8-L3 ｜ SF1 写入与 Neo4j Block 对比

**删除 1,025 条边的中心点，L2 用时 {vd[2]:.2f} ms，L3 用时 {vd[3]:.2f} ms，Block 用时 {vd[4]:.2f} ms。** 同一事务更新一万个点，L3 用时 {bt[-1][3]:.2f} ms，相比 L2 变化 {bt[-1][5]}，仍为 Block 的 {ratio(bt[-1])} 倍。

{table(head,short)}

每格为一次完整客户端操作的中位毫秒数，含提交，不含结果核验。L3 相对 L2 为耗时变化，负值表示更快。Block/L3 大于 1 表示 pgadj 耗时更短。两库使用各自的驱动和写入接口，包含协议、参数和数据库执行的差异。

## 1　24 项 SF1 更新和删除

L3 的中位数有 **{improved}/24** 项低于 L2，**{faster}/24** 项低于 Block。24 项分别计算 L3/L2 后做等权几何平均，耗时变化为 {pct(1,gm)}。这项均值不代表业务流量下的整体吞吐。

{table(head,sf)}

- 相比 L2，耗时上升的项目为 {worse}。
- 与 Block 的比较只适用于本表的写入操作。每项 7 个样本，不能据此断言具有统计显著性。
- VU1–VU6、EU1–EU2 更新原始 SF1 行。其他 16 项使用追加在相同数据库中的星形测试数据，精确控制度数和删除规模。ED4–ED6 的箭头为删除前后的出边数。VD2–VD6 保留邻居，删除中心点和关联边。
- 每项 2 轮预热和 7 轮正式测量，每轮顺序打乱。三个版本的 216 个操作、轮号、写入行数及参数摘要一致。每次自动提交。pgadj 通过 VID/EID 和受管 SQL 修改，Block 预先取得 elementId，按标识查找。批量删边提前给定 EID，级联删除在计时内发现关联边。

## 2　单条插入与批量属性更新

{table(head,ii+bt)}

插入每次新增一个点或一条链上的边。两个数据库均复用连接，先建立输入结构。pgadj 计入清空临时输入、写入一行和调用 mutate，Block 计入 Cypher 及端点查找。丢弃首个建链点以及前 10 轮，每项保留 31 次。插入测试为本轮新增，两库均实测。pgadj 在主写入套件后运行，Block 在单独导入 SF1 和建立索引后运行，初始缓存和额外测试点不同。

批量更新使用相同的 SF1 测试顶点集，每个规模预热一次、正式五次。pgadj 按 VID 数组定位，Block 用 UNWIND 和测试键定位。批量耗时是一次事务的总值，不是每行耗时。

## 3　索引维护工作量

{table('编号 L2扫描 L3扫描 L2_WAL字节 L3_WAL字节 L2端点 L3端点',evidence)}

- 扫描数是受管维护代码处理的邻接项数。WAL 取两次日志插入位置之差，可能包含其他后台活动。端点数代表受影响的槽位数，不能解释为 SQL 次数。
- 第一版只复制 Dense 搜索路径。真实 EU2 仍扫描 {prearc:,} 条，耗时 {pret:.3f} ms。补充混合关系的小组更新后，最终版扫描 {eu[15]:,} 条，耗时 {eu[3]:.3f} ms。L2 相应值为 {eu[11]:,} 条、{eu[2]:.3f} ms。一个点的总度数不能直接反映目标关系组的大小。
- 对照 Neo4j 2026.11.0 的 [DenseKey](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/dense/DenseKey.java#L34-L55) 和 [事务应用逻辑](https://github.com/neo4j/neo4j/blob/60ecacb5367523cd13217e86342047e25c557632/community/block-storage-engine/src/main/java/org/neo4j/internal/blockformat/BlockTransactionApplier.java#L641-L716)，pgadj 先定位类型和方向，再以邻居 VID 和 EID 查找单边。复制叶和祖先，保留旧根供 MVCC 读者使用。迭代器按当前根的分支顺序读，避免串入旧版本的兄弟页。
- EU2 的 WAL 中位数由 {eu[10]:,} B 降至 {eu[14]:,} B。VD6 仍扫描 {vd[15]:,} 条邻接，处理 {vd[17]:,} 个端点，前后扫描量相同。它的收益主要来自合并路由发布和减少小邻接的维护开销。
- 级联删除仍维护全部反向条目。每批最多 2,048 个端点合并发布路由。点属性更新按 NODE 页归组，分段写入旧 TID 日志，每页一次发布新根和字段保留位。点边真值仍在 PostgreSQL Heap。
- 同一端点多条边一起变化、叶下溢、分支空间不足或存储层级转换仍可能完整重排该端点。回滚和老版本留下的物理页需要显式压实。仅支持新实验库，未测试滚动升级。

### 两轮实测的差异

{table('编号 L2 L3初版 L3最终版 Block',again)}

初版和最终版各自从同一套输入重建。主表始终采用最终版，不从两轮中挑最快样本。两版之间增加了混合关系分组更新，批量改点和级联删除代码没有改变。后两者的轮间差异说明绝对时延会波动。EU5 为度 160 的单页场景，两轮均未赶上 L2，需单独复测。每轮写入中可见频繁的 WAL 检查点，三个 PG 实例均采用 32 MiB 的 max_wal_size。

## 4　25 种混合负载

{table('客户端 负载 L2笔/秒 L3笔/秒 Block笔/秒 吞吐变化 L2_P95 L3_P95 Block_P95',mt)}

每种组合单次运行，每个客户端操作自己的中心点，发出 100 笔事务。合计每库 15,500 笔。R100、R95、R80、R50、W100 的读/改点/删边/插边比例依次为 100/0/0/0、95/3/1/1、80/10/5/5、50/20/15/15、0/50/25/25。P95 取最近秩，毫秒。16 客户端纯写测得 L2、L3 和 Block 分别为 {mt[-1][2]}、{mt[-1][3]}、{mt[-1][4]} 笔/秒。同图写事务仍共用一把事务锁，不宜按单客户端时延推断多客户端扩展性。

## 5　LDBC SNB Interactive v2 写查询

{table('模板 业务 变更点数 变更边数 L2 L3 Block',ldrows)}

**共 16 个模板、每库 26 个事务，逐步比对通过。** 表中列第一次执行的变更数。U7 再次用于回复评论，重复插入帖子和评论后检验 D6、D4 和 D1 的级联范围。D7 需删除两层评论，D1 清理测试用户、其相册、帖子与评论链，保留已有的另一位评论作者。

采用[官方 v2 模板](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/tree/cf9eb70be5016f05da0d81944a1c8892c85ebfe5/cypher/queries)，在 SF1 静态数据上连接确定性的新增对象。Neo4j 执行原始 Cypher。pgadj 通过受管 SQL、原生 expand 和 detach_delete 在等价场景下执行，每个查询一笔事务。两端校验点集合、出边、关系属性和删除数量，pgadj 额外核对对应的正反向邻接。没有测试 pgadj 原生 Cypher 写入语法。此处仅验证查询行为，不计 LDBC 标准分数，不用单次时延做速度排名。U1–U8 是新增操作，既有属性覆盖写另见 VU、EU 和批量更新。

## 6　复核前一轮受控图

{table(head,ct)}

受控图批量改 10,000 个点，L3 为 {ct[-1][3]:.2f} ms，Block 为 {ct[-1][4]:.2f} ms。该场景中领先，不能直接外推到 SF1。受控图为独立的 71,966 点、61,761 边实验。L2、Block 来自上次相同脚本，L3 重跑。单点、单边和级联操作预热 20 次、正式 31 次，批量预热 3 次、正式 9 次。受控图使用业务键，测试数据、定位方式与 SF1 不同，单独解读。

## 7　后续优化优先级

1. 先分析 1,000 和 10,000 点批量。将参数解析、Heap 更新、普通索引维护、TID 历史追加和 WAL 刷盘分开计时，确认最大成本后再选下一项改动。
2. 对大量互不相交的写事务评估按端点排序加锁，补充同一端点并发、自环与跨端点批次、死锁重试和旧快照可见性。当前仍串行写入。
3. 复测单页和存储层级转换的回退，扩展同一端点上多条边的一次性叶页修改，并测量连续写入后的旧页增长和压实成本。

## 8　测量边界和复现

- PostgreSQL 18.7，Neo4j Community 2026.11.0，格式 block-block-1.1。共享环境上限 2 CPU、8 GiB 内存。独立运行、CPU 0–1，PG shared_buffers 和 Block page cache 各 1 GiB。Neo4j JVM 堆上限 1 GiB，PG work_mem 32 MiB，内存分配机制不同。图数据、Heap、索引和日志在磁盘，导入排序允许使用临时内存盘。未做冷缓存实验。
- PG 基线 83e4ab9 和 L3 均新建实例。31 份输入、3,181,724 个点、17,256,038 条边。24 项另加 28,026 个点和 27,882 条边，随后追加混合负载测试点。Neo4j 主套件复用 K 阶段相同版本、相同配置的样本，已核对参数摘要、混合读写顺序和批量规模。新增插入和 LDBC 模板重新导入 Block 验证。两轮未交错测量，机器负载、缓存及检查点会引入波动。
- 既有 Cypher 语言检查的 2,092 个执行项中，1,042 个结果相符，1,050 个报错。逐项状态与 J11 基线相同，另有 1,805 项未纳入。这属于已知的语言覆盖缺口，不能据此宣称完整通过 openCypher TCK。
- 重启及 VACUUM 后核对 268 个端点、出向 30,684 条与入向 56,487 条邻接。新增两层和三层树、混合分组、30,002 条边级联和 1,225 点跨页更新验收。通过已提交和未提交变更的立即停机恢复验证，离线页校验无坏页。原始数据和完整实现见源码包 tests/l3，运行 report.py 可重算表格。
"""

(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与样本'),('.md','Markdown'),('-summary.csv','写入明细'),('-mixed.csv','混合负载'),('-samples.csv','原始样本')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-L3 ｜ SF1 写入和 Neo4j Block</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　0.8-L3 · SF1</header><nav>{nav}</nav>{body}</main></html>')
