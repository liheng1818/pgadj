"""Reproduce tables and verify version, parameters, row counts and sample alignment."""
import csv,gzip,hashlib,json,math,sys,subprocess
from pathlib import Path
from statistics import median,geometric_mean
from itertools import product
from collections import defaultdict
assert __debug__
r=Path("results")
old=r/'control'
k=Path("../k/results")
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-L5'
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
vers=['L4','L5','Block']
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
assert (r/"post.log").read_text()==(old/"post.log").read_text()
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

faster=sum(x[3]<x[4] for x in sf)
improved=sum(x[3]<x[2] for x in sf)
gm=geometric_mean(x[3]/x[2] for x in sf)


inserts=[read(old/'pg-insert.json'),read(r/'pg-insert.json'),read(Path('../l3/results/neo-insert.json'))]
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

ld=[read(old/'pg-ldbc.json')]+[read(r/(engine+'-ldbc.json')) for engine in ('pg','neo')]
assert [len(x) for x in ld]==[260,260,260]
assert [[*x[:3],*x[4:]] for x in ld[0]]==[[*x[:3],*x[4:]] for x in ld[1]]==[[*x[:3],*x[4:]] for x in ld[2]]
lnames=['个人','帖子点赞','评论点赞','论坛','论坛成员','帖子','评论','好友关系']
ldrows=[]
states=[]
for v,series in zip(vers,ld):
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

    a,b,c=map(median,ts)
    ldrows.append([op,lnames[int(op[1])-1],n,m,'—' if ret is None else ret,a,b,c,pct(a,b),b/c])
    states.append([op,lnames[int(op[1])-1],a,b,c,pct(a,b),b/c,*map(max,ts)])
positions=[]
for i,(name0,vertices,edges,*rest) in enumerate(ld[0][:26]):
    times=[[ds[i+26*j][3]/1e6 for j in range(3,10)] for ds in ld]
    positions.append([i+1,name0,vertices,edges,*map(median,times),*map(max,times)])
whole=[[sum(x[3] for x in s if x[6]==j)/1e6 for j in range(3,10)] for s in ld]
# Additional fresh restores in reverse order. Preserve each run and pool
# formal timings only; Block references are used once.
reverse=[r/'mirror'/'L4',r/'mirror'/'L5']
for j,base in enumerate(reverse):
    assert 'Bad checksums:  0' in (base/'checksums.txt').read_text()
    assert (base/'post.log').read_text()==(r/'post.log').read_text()
    assert read(base/'prepared.json')==read(r/'prepared.json')
    extra=read(base/'pg-ldbc.json')
    assert len(extra)==260
    assert [x[:3]+x[4:] for x in extra]==[x[:3]+x[4:] for x in ld[j]]
    for i,(op,n,m,t,h,ret,cycle) in enumerate(extra):
        raw.append(['cypher-repeat',vers[j],op,cycle,cycle<3,n+m,t,None,None,None,None,i%26+1,n,m,ret,h])
    ld[j].extend(extra)
    ds=read(base/'pg24.json')
    assert ds['sha']==main[j]['sha'] and ds['warm']==2 and len(ds['samples'])==len(ds['counters'])==216
    aligned([ds['samples'],main[j]['samples'],main[2]['samples']],lambda x:(x[0],x[1],x[3]))
    for (op,it,t,n),(x,y,wal,v) in zip(ds['samples'],ds['counters']):
        assert (x,y,v.get('vertices',v)['changed'])==(op,it,n)
        metric=[wal,tot(v,'scanned_arcs'),tot(v,'hot'),tot(v,'owners')]
        raw.append(['sf1-repeat',vers[j],op,it,it<2,n,t,*metric])
        if it>=2:counters[op,vers[j]].append(metric)
    main[j]['samples'].extend(ds['samples'])
    ins=read(base/'pg-insert.json')
    assert [x[:2] for x in ins]==[x[:2] for x in inserts[j]]
    for op,it,ns in ins:raw.append(['insert-repeat',vers[j],op,it,it<=10,1,ns])
    inserts[j].extend(ins)
more=[read(f/'pg-mixed.json') for f in reverse]
for j in (0,1):
    aligned([more[j]['runs'],mix[j]['runs'],mix[2]['runs']],lambda x:(x[0],x[1],[o for o,t in x[3]]))
    for (n,values),(size,_) in zip(more[j]['sizes'],mix[j]['sizes']):
        assert n==size and len(values)==6
        for it,t in enumerate(values):raw.append(['batch-repeat',vers[j],'B'+str(n),it,it==0,n,t])
for i,row in enumerate(mt):
    for j in (0,1):
        trials=[m['runs'][i] for m in [mix[j],more[j]]]
        row[2+j]=round(median(len(d)*1e9/t for _,_,t,d in trials))
        row[6+j]=p95([v/1e6 for _,_,_,d in trials for op,v in d])
    row[5]=pct(row[2],row[3])
for i,row in enumerate(bt):
    row[2:]=cols([[t/1e6 for m in trials for t in m['sizes'][i][1][1:]]
                  for trials in ([mix[0],more[0]],[mix[1],more[1]],[mix[2]])])
for row in ii:
    row[2:]=cols([[ns/1e6 for x,it,ns in data if x==row[0] and it>10] for data in inserts])
for row in writes:
    values=[[t/1e6 for x,it,t,n in data['samples'] if x==row[0] and it>=2] for data in main]
    row[2:]=[*cols(values),*map(max,values),*[median(z) for version in vers[:2] for z in zip(*counters[row[0],version])]]
sf=[stats(row) for row in writes]
faster=sum(x[3]<x[4] for x in sf)
improved=sum(x[3]<x[2] for x in sf)
def paired_times(pos):
    return [[ds[pos+26*it][3]/1e6 for it in range(len(ds)//26) if it%10>=3] for ds in ld]
for i,row in enumerate(positions):
    times=paired_times(i)
    row[4:]=[*map(median,times),*map(max,times)]
for row,state in zip(ldrows,states):
    pos=next(i for i,x in enumerate(ld[0]) if x[0]==row[0])
    times=paired_times(pos)
    row[5:]=cols(times)
    state[2:]=[*cols(times),*map(max,times)]
whole=[[sum(x[3] for x in ds[j*26:j*26+26])/1e6 for j in range(len(ds)//26) if j%10>=3] for ds in ld]
print('Cypher',ldrows,'total medians',*map(median,whole))
save('summary','test description L4_ms L5_ms Neo4j_ms change_vs_L4 L5_over_Neo L4_max_ms L5_max_ms Neo4j_max_ms L4_WAL_bytes L4_arcs L4_HOT L4_owners L5_WAL_bytes L5_arcs L5_HOT L5_owners',
     [row+['']*(18-len(row)) for row in writes+ii+bt+states])
save('mixed','clients load L4_tps L5_tps Neo4j_tps tps_change L4_p95_ms L5_p95_ms Neo4j_p95_ms',mt)

def tck(path):
    return [(item['id'],item['status']) for item in json.load(gzip.open(path))['results']]
assert tck(r/'language.json.gz')==tck('../j11/results/language.json.gz')
for mode in ('smoke','layers','mvcc','fault','snapshot','fields','coverage','mixed','wide','granular','rebind','retained',
             'dense','deep','cascade','batch','hub','durable','writes','local','parallel','reclaim','spans','scopes','recycle5','bulk5','tck5','semantic','guards'):
    assert 'Bad checksums:  0' in (r/('checksums-'+mode+'.txt')).read_text()
    assert (r/(mode+'.log')).stat().st_size
for mode,ok in [('local','paired direct leaf'),('writes','original statement hashes'),
                ('reclaim','32 replacements'),('reclaim','allocation after crash'),('parallel','UNWIND 10,000')]:
    assert ok in (r/(mode+'.log')).read_text()
import re
prior=r/'first'
for run in (old,r,prior,r/'paired'):
    assert 'Bad checksums:  0' in (run/'checksums.txt').read_text()
    assert (run/'post.log').read_text()==(r/'post.log').read_text()
    assert len(read(run/'pg-ldbc.json'))==260
    assert read(run/'pg24.json')['sha']==main[0]['sha']
assert read(old/'prepared.json')==read(r/'prepared.json')
assert (r/'neo-ldbc.json').read_bytes()==Path('../l4/results/neo-ldbc.json').read_bytes()
assert (r/'seed.sha256').stat().st_size==65
assert 'Bad checksums:  0' in (r/'pristine.txt').read_text()
assert 'PASS fail-closed signature' in (r/'guards.log').read_text()
assert (r/'tck5.log').read_text().count('PASS ')==13
p=read(r/'d1-plan.json')
assert [p[x] for x in ('Delete vertex inputs','Unique detach expands','Unique edge deletes')]==[60,5,23]
assert 'PASS branch and slot WAL replay' in (r/'recycle5.log').read_text()
assert 'PASS multi-page directory' in (r/'recycle5.log').read_text()
runs=[read(x/'complex.json') for x in [old,r]]
assert runs[0]['pairs']==runs[1]['pairs'] and runs[0]['query']==runs[1]['query']
cr=[]
for i in range(4):
    metrics=[]
    for v,set0 in zip(vers,runs):
        z=set0['runs'][i]
        w,n,hot=z['workers'],z['n'],z['hot']
        assert (w,n,hot)==[(1,60,False),(4,50,False),(16,40,False),(16,15,True)][i]
        assert len(z['samples'])==w*n
        delta=(n+1)*(w if hot else 1)
        assert z['after']==[[a+delta,b+delta] for a,b in z['before']]
        for j,(t,_,_) in enumerate(z['samples']):
            raw.append(['path',v,('hot' if hot else 'disjoint')+str(w),j,False,2,t])
        metrics.extend([round(w*n*1e9/z['elapsed']),p95([a[0]/1e6 for a in z['samples']])])
    cr.append([w,'同一路径' if hot else '独立路径',w*n,*metrics,pct(metrics[0],metrics[2])])
for j,base in enumerate(reverse):
    alt=read(base/'complex.json')
    assert alt['query']==runs[j]['query'] and alt['pairs']==runs[j]['pairs']
    for i,z in enumerate(alt['runs']):
        a=runs[j]['runs'][i]
        assert (z['workers'],z['hot'],z['n'],z['after'])==(a['workers'],a['hot'],a['n'],a['after'])
        assert len(z['samples'])==len(a['samples'])
        cr[i][3+2*j]=round(median(len(g['samples'])*1e9/g['elapsed'] for g in (z,a)))
        cr[i][4+2*j]=p95([x[0]/1e6 for g in (z,a) for x in g['samples']])
        cr[i][7]=pct(cr[i][3],cr[i][5])
        for idx,(t,_,_) in enumerate(z['samples']):
            raw.append(['path-repeat',vers[j],('hot' if z['hot'] else 'disjoint')+str(z['workers']),idx,False,2,t])
save('samples','suite version operation round warmup affected ns WAL_bytes probes HOT owners step vertices edges returned sha256',[v+['']*(16-len(v)) for v in raw])
point=bt[-1]
fast=sum(x[6]<x[7] for x in ldrows)
gain=sum(x[6]<x[5] for x in ldrows)
d1=next(x for x in ldrows if x[0]=='D1')
m1,m2,m3=map(median,whole)
def history_row(base,tag):
    tx=read(base/'pg-mixed.json')
    w,prof,ns,data=tx['runs'][-1]
    assert w==16 and prof=='W100' and len(data)==1600
    batch=tx['sizes'][-1][1]
    ops=read(base/'pg-ldbc.json')
    us=median(x[3]/1e6 for x in ops if x[0]=='D1' and x[-1]>=3)
    chain=median(sum(x[3]/1e6 for x in ops if x[-1]==j) for j in range(3,10))
    reads=tx['runs'][-5]
    assert reads[:2]==[16,'R100']
    return [tag,median(batch[1:])/1e6,us,chain,round(len(data)*1e9/ns),round(len(reads[-1])*1e9/reads[2])]
history=[history_row(f,v) for f,v in [(Path('../l4/results'),'历史 L4'),(prior,'首轮 L5 候选'),(old,'同底库 L4 · 1'),(r/'paired','L5 共用 C 校验前'),(r,'L5 最终版 · 1'),(reverse[1],'L5 最终版 · 2'),(reverse[0],'同底库 L4 · 2')]]
diag=read(r/'diagnosis.json')
durations=[[float(re.search(r'duration: ([.0-9]+)',s)[1]) for s in row] for row in diag]
assert len(durations)==6 and all(len(i)==2 for i in durations)
share=median(a/b for a,b in durations)
iso=read(r/'isolate.json')
assert len(iso)==40
isolated=[]
for i in range(4):
    xs=[row for row in iso if row[1]==i and row[2]>=3]
    assert len(xs)==7
    isolated.append([i+1,xs[0][0],median(x[3] for x in xs)/1e6,median(x[4] for x in xs),sum(x[5] for x in xs)])
details=[[x[0],x[11],x[15],x[10],x[14],x[5]] for x in writes if x[0][0]=='E' or x[0]=='VD6']
tps=mt[-1]
labels0='测试 内容 L4/ms L5/ms Block/ms 时延变化 L5/Block'
print('path writes',cr,'history',history)
print('summary',gain,fast,point,d1,tps,'share',share)
md=f"""# pgadj 0.8-L5　SF1 写入与历史页复用

PostgreSQL 18.7 · Neo4j Community 2026.11.0 Block · 磁盘热测 · 单机实验

## 1　结论

- **官方写查询**　16 个模板全部直接执行原始 Cypher。按每轮各模板的第一次出现统计，L5 有 {gain} 项比同底库 L4 快，{fast} 项比 Block 快。26 步客户端计时之和的中位数为 L4 {m1:.2f} ms、L5 {m2:.2f} ms、Block {m3:.2f} ms。L5 对 L4 的变化为 {pct(m1,m2)}，对 Block 为 {pct(m3,m2)}。
- **D1 级联删除**　L4 {d1[5]:.3f} ms，L5 {d1[6]:.3f} ms，Block {d1[7]:.3f} ms。独立执行计划记录了 60 次顶点引用，经去重只展开 5 个顶点，实际删除 23 条边。业务返回值仍为 15。
- **万点属性更新**　L4 {point[2]:.3f} ms，L5 {point[3]:.3f} ms，Block {point[4]:.3f} ms。L5 为 Block 的 {point[6]:.2f} 倍，{'达到' if point[6]<=1.2 else '未达到'}时延不超过 Block 1.20 倍的目标。独立诊断表明大部分数据库端耗时集中在内层 UPDATE。
- **并发事务**　16 客户端 W100 的结果依次是 {tps[2]}、{tps[3]}、{tps[4]} TPS。另测含遍历的 Cypher 事务，16 客户端写不同路径时 L5 为 {cr[2][5]} TPS，写同一路径时为 {cr[3][5]} TPS。最终值逐行验算通过。
- **存储**　24 项点边修改与删除中 {improved} 项时延低于 L4，{faster} 项低于 Block。批量触及分散的叶页时可以复用其余叶页。在线回收验证的是同类空间再次使用，文件不会自动缩小。

### 性能验收

| 优先级 | 验收项 | 结果 |
| --- | --- | --- |
| P0 | 万点更新 | 传完整 ID 数组时未达标。两轮正式中位数差异较大，需要继续分解普通索引维护和 WAL 成本 |
| P0 | D1 | 重复物理展开已削减，端到端时延仍高于 L4 和 Block |
| P0 | 并发写 | 独立路径吞吐提高，同一热点和存储接口 W100 仍有回退 |
| P1 | 跨页维护 | 已验证合并、局部重分配、降级直达和旧快照。EU5 为 {sf[10][3]:.3f} ms，较 L4 {sf[10][5]} |
| P1 | 空间复用 | 已验证常用槽、目录和分支复用，TID 日志采用整段安全回卷，长事务和无法刷回的记录仍会阻碍回收 |
| P1 | Cypher | 新增 13 个写场景通过，完整 TCK 仍未通过 |

## 2　测试口径与复测

{table('运行组 万点/ms D1/ms 26步/ms 16写/TPS 16读/TPS',history)}

首轮候选版本在只读对照中也有波动。复测前修复了多页降为直接叶的回归，并补充完整重建时的旧树退役。主表对比同底库 L4 和最终 L5。考虑到主机时延波动，增加 L5 再到 L4 的逆序复测，两组都计入总体结果。两版各有两轮独立运行，时延和 P95 合并各轮正式样本计算，TPS 取两次吞吐的均值。Block 沿用一次历史运行。L4、共用校验前的 L5 和最终 L5 均依次从同一份未写入的磁盘基图恢复。写入器最终复用 C 语言读路径的绑定校验，逐语句核对图、Heap、触发器、索引绑定和物理文件，省去重复调用 PL/pgSQL 的开销。没有跨语句缓存快照或元数据。快照中没有 TID 历史、路由版本和退役记录。物理表、三个 Store 和普通索引相同，安装脚本包含空的 L5 辅助回收队列，L4 不访问该表。每次启动都检查对应二进制指纹。离线底库压缩件在测试期间保留于临时空间，各次运行的活跃数据、WAL 均在磁盘上。

基图由 31 份校验过的 SF1 输入构建，共 3,181,724 个点和 17,256,038 条边。存储专项另有 28,026 个点和 27,882 条边。测试固定 2 个 CPU 和 8 GiB 环境。PostgreSQL shared_buffers 与 Neo4j page cache 各 1 GiB，Neo4j JVM 堆上限 1 GiB。PG work_mem 32 MiB，max_wal_size 32 MiB，WAL 压缩开启，持久化开启。建库排序允许临时空间。两版使用顺序和逆序两次对照，未做随机化多轮试验，环境抖动仍可能影响结果。相近差异不宜解读为稳定优势。

Block 复用相同参数与计时边界的原始样本。官方写查询来自 L4，点边插入来自 L3，其余专项来自 K。版本为 block-block-1.1。新增加的并发 Cypher 场景没有同口径 Block 数据。全程只做热测和抽取查询验证，未运行 LDBC 标准驱动，无官方计分。

## 3　逐条对比官方 Cypher

{table('编号 对象 点变更 边变更 返回计数 L4/ms L5/ms Block/ms L5变化 L5/Block',ldrows)}

每次运行执行 10 轮，每轮 26 个有顺序依赖的步骤，前 3 轮预热。上表每轮取各模板的第一次出现，避免混合不同参数。pgadj 每版合并两次运行共 14 个计时，Block 取历史运行的 7 个计时。下表保留所有位置。时延比小于 1 表示 L5 更快。耗时含客户端提交和取结果，正确性核对在计时之外。

两端使用 [LDBC SNB Interactive v2 写查询模板](https://github.com/ldbc/ldbc_snb_interactive_v2_impls/tree/cf9eb70be5016f05da0d81944a1c8892c85ebfe5/cypher/queries)，逐条比对 SHA-256、点边变更数和返回值。U1–U8 为新增对象和关系，已有属性的修改另由专项覆盖。写入参数构成连接到原有 SF1 对象的确定性业务序列。程序逐次校验测试对象、已检查的关系及属性，pgadj 还核对反向索引。未逐属性比对整库。

### 26 个执行位置

{table('序号 模板 点 边 L4/ms L5/ms Block/ms L4最大 L5最大 Block最大',positions)}

## 4　批量属性更新和时间分解

{table(labels0,bt)}

每一档预热一次、正式五次，每批修改相同字段、写入相同值。客户端仍传完整 ID 数组。逐项确认连续递增后，内层 UPDATE 才能使用范围条件。索引回调收集 Heap 新根，按 NODE 页排序，再按 TID 日志页追加旧定位，最后用 Generic WAL 分页发布新定位。没有绕过 Heap、触发器、现有索引或同步提交。

以下诊断来自最终版本计时结束后的单独实验，仅用于定位耗时。四段批量实验前各执行 VACUUM 和 CHECKPOINT，每段预热 3 次、正式 7 次。array 从客户端传数组，series 在服务器构造同样的 ID 序列。只适用于连续 ID 的传参方式没有用于主表。

{table('段 输入 中位/ms WAL中位/字节 检查点计数增量',isolated)}

另采集了 6 次 auto_explain 嵌套计划。内层 UPDATE 占外层 pgadj.mutate 服务端执行时间的中位比例为 {share:.1%}。内层含扫描、Heap 写入、普通索引维护以及图绑定回调。两者之差还包含绑定校验、TID 日志与 NODE 维护等工作，不能当作单独图索引成本。这组计划使用服务端序列，也不包括网络、客户端解码和最终提交。

{table('样本 内层UPDATE/ms 外层函数/ms 差值/ms 占比',[[i,a,b,b-a,f'{a/b:.1%}'] for i,(a,b) in enumerate(durations,1)])}

## 5　并发与写入语义

### 原有读写混合

{table('客户端 负载 L4/TPS L5/TPS Block/TPS L5变化 L4/P95毫秒 L5/P95毫秒 Block/P95毫秒',mt)}

每客户端 100 笔，每次运行 25 组共 15,500 笔。R100、R95、R80、R50、W100 对应的读、改点、删边、插边占比分别为 100/0/0/0、95/3/1/1、80/10/5/5、50/20/15/15、0/50/25/25。W100 采用存储接口，包含临时表插边。吞吐越高越好。

### 新增 Cypher 路径事务

{table('客户端 写入目标 正式事务 L4/TPS L4/P95毫秒 L5/TPS L5/P95毫秒 吞吐变化',cr)}

```cypher
{runs[1]['query']}
```

每客户端预热 1 笔。每笔在同一事务中遍历一条真实 KNOWS 关系，给终点和关系上的时间值各加 1。校验最终两个字段的增量、当前 Heap TID 和邻接 TID。热点组还检查返回的新值无重复。正式事务数为每次运行的数量。4 客户端独立路径吞吐改变 {cr[1][7]}，16 客户端改变 {cr[2][7]}。16 客户端写同一路径时，吞吐改变 {cr[3][7]}，P95 从 {cr[3][4]:.2f} ms 增至 {cr[3][6]:.2f} ms。

由 MATCH、WITH、UNWIND 等只读子句确定目标后，单个 SET 或 REMOVE 可以走共享图锁。对小目标集按顶点、边及 ID 顺序加行锁，以新快照重读，目标变化时返回 SQLSTATE 40001。超过 32 个输入或锁预算时尝试升级，失败需要事务重试。CREATE、MERGE、DELETE 和多写子句仍受图级互斥保护。

## 6　存储接口

{table(labels0,ii+sf)}

插入各先运行 10 次，正式计时 31 次。其他 24 项各 9 组参数，前 2 组预热。下表列出不同操作的记录检查量和 WAL 增量中位数。scanned_arcs 合并正反向，整页解码计条数，编码列查找计探测次数，不能换算为磁盘读取页数。

{table('编号 L4检查量 L5检查量 L4记录WAL/B L5记录WAL/B 延迟变化',details)}

## 7　验收与限制

- 新增 scopes、spans、recycle5、bulk5、semantic、tck5 和 guards 七组验收。故意更改签名、文件身份和索引绑定时，SQL 与 Cypher 两种写入口均拒绝修改。跨叶更新在 2 万条出边中修改 3 个相隔较远的键，含反向端点检查 1,342 条记录。批删 520 条压缩反向边，检查 3,300 条记录。原快照仍可读，当前结果按 EID 和 TID 与 Heap 比对。
- 多页树跨分隔键时收集内部页的上界，重写受影响的连续叶区间，删除时带相邻兄弟一起重分配，再生成上层分支。未修改的叶页由新根共享。跨类型、超出 4,096 项的单端批次或跨层级迁移仍可能重排整个端点。
- XD 槽、目录槽、分支、目录根和目录子页按图代和物理类型排队。旧快照经过 PostgreSQL 全局可见性检查后才允许复用。反复改写 128 次验证文件大小稳定，另测 87 个关系组的多页目录、崩溃恢复和中止后再分配。未覆盖所有页分配中止造成的孤页，长事务仍可能推迟复用。
- 旧 TID 页仅在 VACUUM 已清除所有可达历史引用且没有行走历史的读者后重新编号，保存高水位并复用原文件。失效记录无法安全刷回或没有可见行时会保守延期。万点测试先持有旧快照，再释放并执行两次 VACUUM，连续 4 轮复用并逐行核对 TID。未实现任意历史链的独立回收。
- 写前端支持多输入 MERGE、匿名目标、字面量和参数映射的 SET +=、列表内参数映射及映射返回。13 个额外 openCypher 官方写场景执行原始文本，核验返回值与受影响对象数量。已有 36 个选定用例通过。2,092 条语言探针中 1,042 条相符、1,050 条报错，状态与 J11 逐项一致。有限标签和字段映射、带绑定端点的单目标 MERGE、READ COMMITTED 与管理权限限制依然存在。
- SF1 两版重启与 VACUUM 后均核验了 268 个端点的 30,684 条出向、56,487 条入向邻接。离线校验未发现坏页。验证不等同生产级的完整事务隔离、复制和故障矩阵。请在新建测试实例安装，不要替换已有数据库的动态库。

## 8　可复核的结论与下一步

优先定位热点写锁的等待和重读，分别核算目标发现、行锁、重读和更新。D1 应单独记录可变长匹配、输入物化、删除和回收排队时间。万点更新应先在普通索引配置不变的前提下分解 Heap、普通索引、图回调和 WAL，再决定是否增加紧凑的批量传参接口。连续 ID 的独立诊断只可作为线索。

复核入口在 tests/l5/report.py。主表读取 results/control、results 及 results/mirror/L4、results/mirror/L5，首轮候选保留在 results/first，优化绑定校验前的同底库结果保留在 results/paired。源码包中还包含原始计时、D1 执行计划、诊断计划和输入版本指纹。
"""
(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与样本'),('.md','Markdown'),('-summary.csv','写入明细'),('-mixed.csv','混合负载'),('-samples.csv','原始样本')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-L5 ｜ SF1 写入和 Neo4j Block</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　0.8-L5 · SF1</header><nav>{nav}</nav>{body}</main></html>')
