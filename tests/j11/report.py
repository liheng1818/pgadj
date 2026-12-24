"""Recheck raw SF1 timing evidence, execution plans and saved baselines."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-J11'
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
baseline=read('../j10/results/bench.json')
assert s['query_sha256']==baseline['query_sha256']
assert all(s['settings'][k]==v for k,v in baseline['settings'].items())
assert all(s['settings'][x]=='on' for x in ('pgadj.enable_trail_batch','pgadj.enable_frontier_paths'))
assert read(r/'storage.json')==read('../j10/results/storage.json')
assert [[v[:2] for v in x] for x in s['rounds']]==[[v[:2] for v in x] for x in baseline['rounds']]
previous=values(baseline,2)
historical=json.load(gzip.open('../j10/results/plans.json.gz'))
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
def write(suffix,rows):
    with (out/f'{name}-{suffix}.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
def sample_ok(v):
    assert v[2]>0 and v[3]==ans[tuple(v[:2])] and v[4]==plans[f'{v[0]}-{v[1]}']['Plan']['Results']

series=dict(J11=now,J10=previous,J4=prior,Block=block)
abba=[read(r/f'abba-{j}.json') for j in range(4)]
assert [z['version'] for z in abba]==['J11','J10','J10','J11']
assert abba[0]['sha256']==abba[3]['sha256']!=abba[1]['sha256']==abba[2]['sha256']
assert all(len(t['sha256'])==64 for t in abba)
assert all((z['warm'],z['formal'],len(z['rounds']))==(2,3,5) for z in abba)
ab=[values(z,2) for z in abba]
for k,i,j in [('paired11',0,3),('paired10',1,2)]:
    series[k]={p:ab[i][p]+ab[j][p] for p in pairs}
metrics+=['Correlated source hits','Correlated source builds','Correlated fallbacks','Predicate reuse',
          'Route keys','Route blocks','Reachability states','Reachability hits','Cyclic suffixes']
def group(ps):
    z={v+'_ms':mean(median(series[v][p]) for p in ps) for v in series}
    z['change_J10_pct']=100*(z['J11_ms']/z['J10_ms']-1)
    z['change_ABBA_pct']=100*(z['paired11_ms']/z['paired10_ms']-1)
    z['J11_over_Block']=z['J11_ms']/z['Block_ms']
    z.update({m:sum(plans[f'{k}-{i}']['Plan'][m] for k,i in ps) for m in metrics})
    return z
summary={k:group([(k,i) for i in range(5)]) for k in keys}
agg={k:group([p for p in pairs if p[0].startswith(k)]) for k in ['IS','IC']}
total=agg['ALL']=group(pairs)
write('summary',[dict(query=k,**v) for k,v in list(summary.items())+list(agg.items())])
write('inputs',[dict(query=k,case=i,**group([(k,i)]),answer_sha256=ans[k,i],
                      plan=plans[f'{k}-{i}']['Plan']['Operators'],decisions=plans[f'{k}-{i}']['Plan']['Graph decisions'],
                      **{f'ABBA_{n}_ms':median(a[k,i]) for n,a in enumerate(ab)}) for k,i in pairs])
def fmt(x):return f'{x:.3f}'
def wins(tag):return sum(v[tag]<0 for v in summary.values())
def slow(tag):return '、'.join(k for k in keys if summary[k]['J11_ms']>summary[k][tag+'_ms']) or '无'

# Independent rule intervention, all measured samples including warm-up.
from collections import Counter
def read_gz(f):
    with gzip.open(f,'rt') as src:return json.load(src)
focus=['IC14','IC12','IC5']
modes={'IC14':['off','on'],'IC12':['off','predicate_cache','reach_sets','on'],'IC5':['off','on']}
diag=read_gz(r/'diagnose.json.gz')
def sw(k,mode):
    return [diag[f'{k}-{mode}-{i}'] for i in range(5)]
def swtime(k,mode):
    return mean(median(v[2] for v in trial['samples']) for trial in sw(k,mode))/1e6
def work(k,field,source=plans):
    return sum(source[f'{k}-{i}']['Plan'][field] for i in range(5))
def p(v):return f'{v:+.1f}%'
def rel(a,b):return (a/b-1)*100
def net(a,b,qs):return rel(sum(summary[k][a+'_ms'] for k in qs),sum(summary[k][b+'_ms'] for k in qs))
n_diag=0
for k in focus:
    for mode in modes[k]:
        for i,trial in enumerate(sw(k,mode)):
            assert len(trial['samples'])==7 and len(trial['warm'])==2
            for v in trial['warm']+trial['samples']:
                assert v[:2]==[k,i]
                sample_ok(v)
                n_diag+=1
assert n_diag==360 and len(diag)==40
assert (r/'bench.log').read_text().strip().endswith('PASS 105 plans 1050 answers')
for idx,z in enumerate(abba):
    assert f"verified {z['version']} {idx} 525 {z['sha256']}" in (r/'recheck.log').read_text()
logs=(r/'diagnose.log').read_text().splitlines()
for k in modes:
    for flag in modes[k]:
        elapsed,=[float(t.split()[2]) for t in logs if t.startswith(k+' '+flag+' ')]
        assert abs(elapsed-swtime(k,flag))<1e-6
assert work('IC14','Correlated source builds')>0
assert all(sw('IC14','off')[i]['plan']['Plan']['Correlated source builds']==0 for i in range(5))
assert all(sw('IC12','off')[i]['plan']['Plan']['Reachability states']==0 for i in range(5))
assert all(sw('IC5','off')[i]['plan']['Plan']['Route keys']==0 for i in range(5))
for k in ['IC5','IC14','IC12']:
    assert work(k,'Correlated fallbacks')==0
for flag in ['correlate','reach_sets','predicate_cache','sorted_routes']:
    assert s['settings']['pgadj.enable_'+flag]=='on'
assert work('IC14','Correlated source hits')>0 and work('IC12','Reachability hits')>0
assert work('IC5','Route keys')>work('IC5','Route blocks')>0
j10_same=abba[1]['sha256']==read('../j10/results/abba-0.json')['sha256']
assert (r/'source-check.txt').read_text().strip()=='Verified 31 source hashes'
blocks=int(re.search(r'Blocks scanned:\s+(\d+)',(r/'checksums.txt').read_text())[1])
initial=[read(r/'before-guard'/f'abba-{i}.json') for i in range(4)]
assert [t['version'] for t in initial]==['J11','J10','J10','J11']
assert initial[0]['sha256']==initial[3]['sha256']!=initial[1]['sha256']==initial[2]['sha256']
first=[values(t,2) for t in initial]
def initial_delta(k):
    def latency(i,j):return mean(median(first[i][k,c]+first[j][k,c]) for c in range(5))
    return rel(latency(0,3),latency(1,2))
for test in ['stage','routes','language','changes','recovery','']:
    assert 'Bad checksums:  0' in (r/('checksums'+('-'+test if test else '')+'.txt')).read_text()
    if test:assert 'Traceback' not in (r/(test+'.log')).read_text()
assert (r/'stage.log').read_text().count('PASS')>=26
assert (r/'recovery.log').read_text().count('PASS')==2
assert 'PASS waiting reader retries' in (r/'changes.log').read_text()
assert 'PASS queued writer' in (r/'changes.log').read_text()
assert (r/'pgxs.log').read_text().count('Bad checksums:  0')==5
inventory=read_gz('inventory.json.gz')
def lang(suffix):
    data=read_gz(r/('language'+suffix+'.json.gz'))
    outcome={x['id']:x['status'] for x in data['results']}
    assert Counter(outcome.values())==data['counts']
    assert set(outcome)=={i for i,v in enumerate(inventory['tests']) if v['category']=='execute'}
    return outcome
a,b=lang('-j10'),lang('')
old,new=Counter(a.values()),Counter(b.values())
errors=Counter(inventory['tests'][i]['path'].split('/')[-2] for i in b if b[i]=='error')
assert new['pass']>=1042 and not new['different'] and not new['client']
assert all(b[i]=='pass' for i in a if a[i]=='pass')
coverage=r/'language-coverage.csv'
with coverage.open(encoding='utf-8-sig') as f:
    records=list(csv.DictReader(f))
    assert len(records)==len(inventory['tests'])
    for i,v in enumerate(records):
        assert v['J10']==a.get(i,'not run') and v['J11']==b.get(i,'not run')
(out/(name+'-tck.csv')).write_bytes(coverage.read_bytes())
nblock=sum(v['J11_over_Block']<1 for v in summary.values())
others=[k for k in keys if k not in focus]
regress=sorted([k for k in keys if summary[k]['change_ABBA_pct']>0],key=lambda k:-summary[k]['change_ABBA_pct'])
def rows_md(rows):
    return '\n'.join('| '+' | '.join(str(c) for c in row)+' |' for row in rows)
def fmtrow(k,title,v):
    return [k,title,*[fmt(v[x+'_ms']) for x in ['J11','J10','J4','Block','paired11','paired10']],p(v['change_ABBA_pct'])]
table=rows_md([fmtrow(k,t,summary[k]) for k,t in zip(keys,titles)]+[fmtrow('全部','等权均值',total)])
diffs=rows_md([[k,fmt(swtime(k,'off')),fmt(swtime(k,'on')),p(rel(swtime(k,'on'),swtime(k,'off'))),
                sum(median(t['samples'][j][2] for j in range(7))<median(u['samples'][j][2] for j in range(7))
                    for t,u in zip(sw(k,'on'),sw(k,'off')))] for k in focus])
slowest='、'.join(k+' '+p(summary[k]['change_ABBA_pct']) for k in regress) or '无'
def delta(k):
    v=summary[k]
    return f"{fmt(v['paired10_ms'])} → {fmt(v['paired11_ms'])} ms（{p(v['change_ABBA_pct'])}）"
def fmtwork(k,m):
    return f"{work(k,m,historical):,} → {work(k,m):,}"
hot=summary['IC5']
netrest=net('paired11','paired10',others)
st=read(r/'storage.json')

def per_input(k):
    return rows_md([[k,i,fmt(median(series['paired10'][k,i])),fmt(median(series['paired11'][k,i])),
        p(rel(median(series['paired11'][k,i]),median(series['paired10'][k,i]))),
        fmt(median(block[k,i])),plans[f'{k}-{i}']['Plan']['Results']] for i in range(5)])
changes=[(k,summary[k]['paired11_ms']-summary[k]['paired10_ms']) for k in regress]
worst='、'.join(f'{k} 增加 {d:.3f} ms' for k,d in sorted(changes,key=lambda x:-x[1])[:3])
ic5cost=100*hot['paired11_ms']/sum(v['paired11_ms'] for v in summary.values())
rounds=rows_md([[k,p(initial_delta(k)),p(summary[k]['change_ABBA_pct']),p(rel(swtime(k,'on'),swtime(k,'off'))),
    sum(median(series['paired11'][k,i])<median(series['paired10'][k,i]) for i in range(5))] for k in focus])
ic5_diffs=[(i,median(series['paired11']['IC5',i])-median(series['paired10']['IC5',i])) for i in range(5)]
ic5_slower='，'.join(f'参数 {i} 慢 {d:.3f} ms' for i,d in ic5_diffs if d>0)
ic5_note=('IC5 的平均收益受参数分布影响。'+ic5_slower+'。后续应按实际扇出、中间键数和页内聚集程度比较批量与单键访问成本。') if ic5_slower else ''
md=f"""# pgadj 0.8-J11 · 通用图优化器和 SF1 静态只读验证

**同一磁盘实例交替复测的端到端均值从 J10 的 {fmt(total['paired10_ms'])} ms 变为 J11 的 {fmt(total['paired11_ms'])} ms，变化 {p(total['change_ABBA_pct'])}。** 三项重点查询中，IC14 为 {delta('IC14')}，IC12 为 {delta('IC12')}，IC5 为 {delta('IC5')}。

收益集中在这三项。其余 18 项的交替复测均值变化 {p(netrest)}。J11 主测与历史 Neo4j Block 相比，{nblock} 项更快。Block 数据来自早期的 33 项混排，跨库结果仅作参考。

## 01　逐条端到端时延

单位为毫秒。每组参数先取正式样本中位数，再对每条查询的五组参数等权平均。主测使用 7 轮正式样本，交替复测使用每版 6 轮正式样本。末列比较两版交替复测，负数表示耗时下降。

| 查询 | 内容 | J11 主测 | J10 存档 | J4 存档 | Block 存档 | J11 交替 | J10 交替 | 变化 |
|---|---|---:|---:|---:|---:|---:|---:|---:|
{table}

**回退观察。** 交替复测更慢的有 {slowest}。按绝对时延计，{worst}。该测试每版只有两个连续运行区段，微小变化不能单独证明存在稳定回退。IC5 仍占 21 项等权时延总和的 {ic5cost:.1f}%，IC12 的通用执行链路也仍慢于 J4 的历史结果。

## 02　优化规则与独立对照

在 J11 上逐项切换相关规则，每组参数各预热 2 轮、正式测量 7 轮。每轮打乱输入顺序，组内交替或打乱开关顺序。其余规则保持默认，所有 360 次结果校验通过。下表与跨版本比较采用不同的运行批次，耗时不宜直接相减。

| 查询 | 相关规则关闭 ms | 相关规则开启 ms | 变化 | 五组中更快的组数 |
|---|---:|---:|---:|---:|
{diffs}

- **IC14 相关模式的路径计数。** 对端点都有等值键、投影为常量的定长相关模式，按起点构建终点到合法路径条数的映射。遇到相同起点时查表，保留平行边与同一条路径内不能重复使用一条边的约束。重合的 OR 分支只计一次。五次计划共构建 {work('IC14','Correlated source builds')} 次，复用 {work('IC14','Correlated source hits')} 次。检查边数从 J10 到 J11 为 {fmtwork('IC14','Edges examined')}。全部最短路径和权重仍参加结果校验。
- **IC12 只判断集合成员时共享可达性结果。** 只在列表的唯一用途是 IN、无界路径下限为零、谓词可在端点求值等条件成立时使用。保留零跳和自环，遇到环时不缓存尚未证实的否定结论。可达性状态数 {work('IC12','Reachability states'):,}，复用 {work('IC12','Reachability hits'):,} 次。顶点 Heap 访问 {fmtwork('IC12','Vertex heap')}，检查边数 {fmtwork('IC12','Edges examined')}。单开顶点谓词缓存为 {fmt(swtime('IC12','predicate_cache'))} ms，单开可达性复用为 {fmt(swtime('IC12','reach_sets'))} ms。二者消除的工作有重叠。
- **IC5 按 NODE 页读取已排序的中间顶点。** 在分组路径计数中每窗最多处理 256 个不同 VID。同一 NODE 页共享一次锁和固定缓冲区操作，释放后再验证可见性。{hot['Route keys']:,} 个路由键分成 {hot['Route blocks']:,} 次页内处理，平均每次 {hot['Route keys']/hot['Route blocks']:.1f} 个键。检查边数 {fmtwork('IC5','Edges examined')}。这减少了重复的页访问操作，未改变逻辑边数。该计数不能解释为物理磁盘读次数。

以上工作量取每条查询五份独立 EXPLAIN ANALYZE 之和。规则由已绑定的表达式、路径约束、工作内存和批量大小触发。没有按 LDBC 编号、表名、标签或属性名分派。这些新增规则仍以语义条件和阈值为主，未形成全面的成本模型。

### 跨批次检查

第一次测量后，在双会话测试中发现过期快照可能尝试打开已删除的关系。修正该错误路径后，重新装载 SF1，在新的磁盘实例上重跑主测、四段交替测试和开关对照。下表保留第一批交替数据用于观察波动。其他表格统一采用修复后的结果，不混合两个二进制版本。最终交替复测的 J10 二进制与历史归档{'相同' if j10_same else '不同'}。

| 查询 | 第一批交替变化 | 最终交替变化 | 最终开关变化 | 最终交替中更快的参数组数 |
|---|---:|---:|---:|---:|
{rounds}

{ic5_note}

### 重点查询分参数结果

| 查询 | 参数号 | J10 交替 | J11 交替 | 变化 | Block 存档 | 返回行数 |
|---|---:|---:|---:|---:|---:|---:|
{per_input('IC14')}
{per_input('IC12')}
{per_input('IC5')}

## 03　事务更新和并发边界

新增管理员接口 `pgadj.apply_changes`。调用方提交预期代次、临时点表和边表的完整行，以及待删除的 VID 和 EID。先删除边和顶点，再写入顶点和边。单个 PostgreSQL 事务内重建三个 Store 及绑定并恢复模型编号。图标识稳定，代次切换。直接对受保护 Heap 执行 DML 仍被拒绝。

| 验证 | PostgreSQL 18 实测 |
|---|---|
| 插入、覆盖、删除和撤销 | 提交可见，回滚恢复原图、索引和模型，失效端点与重复键被拒绝 |
| 双会话读写冲突 | 活跃读事务可阻塞写者，写者可阻塞后到的读者与另一写者 |
| 读者等待时图已替换 | 修复旧关系 OID 已失效时的内部错误。返回 SQLSTATE 40001，重试整个事务后新查询与预备语句读到新图 |
| 两个写者和旧快照 | 等待的写者重新检查代次，旧代次及已过期的可重复读快照均返回 40001 |
| 两次立即停库和 WAL 恢复 | 已提交代次保留，未提交代次在强制检查点后仍可回滚，图结果与 Heap 一致 |

以上为独立小图上的正确性验证。更新仅支持 READ COMMITTED 管理操作，需在两张 Heap 表上取得 ACCESS EXCLUSIVE 锁，写者还要串行访问注册表。成本随整图规模增加。当前没有逐边在线增量维护、Cypher 写语句、跨代并发无阻塞读取或混合吞吐结论。调用方应在 40001 后回滚并重读最新代次，重新核对业务变更。

## 04　语言与验收覆盖

固定 [openCypher TCK 提交](https://github.com/opencypher/openCypher/tree/{inventory['pin']}/tck/features)，对 {len(inventory['sources'])} 份 feature 文件展开场景和示例，共 {len(inventory['tests']):,} 个实例。离线清单保留每个实例的文件、行号、场景名和筛选原因。执行其中不依赖图数据、预期输出可映射到 PostgreSQL 类型、无需参数和初始化步骤的 {len(a):,} 个正向实例。

| 同一批值比较 | 结果一致 | 结果不同 | 报错 | 未执行 |
|---|---:|---:|---:|---:|
| J10 | {old['pass']} | {old['different']} | {old['error']} | {len(inventory['tests'])-len(a)} |
| J11 | {new['pass']} | {new['different']} | {new['error']} | {len(inventory['tests'])-len(a)} |

新增列表量词 all、any、none、single，列表切片、range、类型转换、字符串和数值函数，调整 XOR 优先级、NaN 和不可比较值处理。原有 {old['pass']} 个一致结果全部保留。{sum(a[i]=='different' and b[i]=='error' for i in a)} 个原先返回错误值的用例现在显式报错，仍计失败。剩余错误中 {errors['temporal']} 个来自时间类型，{errors['quantifier']} 个来自含随机函数的量词场景。未执行的场景包括建图、参数、负向诊断、写入副作用和其他返回形状。仅核对结果值和要求的行顺序，未验证全部列名、错误分类或副作用。**完整 Cypher 语言和全量 TCK 尚未通过。**

另外，独立网络图的 26 组开关对照、20,000 条平行路径的批处理、可见性映射开关和原有五组 PGXS 回归通过。旧的 36 个 TCK 子集用例单独保留，不与上表累加。

## 05　方法、限制与复现

- PostgreSQL 18.7，绑定 CPU 0 和 1，shared_buffers 1 GiB，work_mem 32 MiB，关闭 JIT 与并行查询，开启 fsync。3,181,724 个顶点和 17,256,038 条边保存在磁盘 Heap。NODE、Relationship XD 和 Dense 合计 {sum(st[x] for x in ('node','rxd','dense')):,} 字节，与 J10 一致。保留既有属性和标签索引。临时装载排序可用内存文件系统，正式查询使用默认磁盘临时表空间。
- 31 个源文件验证摘要。全部 21 条只读查询沿用原始模板，每条 5 组输入。J11 主测 3 轮预热和 7 轮正式测试共 1,050 次，交替复测按 J11、J10、J10、J11 切换同库二进制，每段 2 轮预热加 3 轮正式，共 2,100 次。每轮混排。每个样本从客户端执行预备语句计到完整取回结果，执行计划采集与摘要校验在计时外。沿用历史列顺序、并列和无序集合的规范化逻辑。停库校验 {blocks:,} 个数据块，坏校验和为零。
- Neo4j Community 2026.11.0 Block 复用本机 Bolt 的历史 3 轮样本，页缓存和 Java 堆上限各 1 GiB。J4 复用 7 轮历史结果。跨库的协议、属性索引、运行时和混排不同，端到端差距不能直接归因于物理索引。没有重测冷读、B-tree 或写入流，结果属于静态热测，未经 LDBC 认证。
- 源码包 tests/j11/README.md 说明复现方式、事务接口和限制。参数 CSV 和网页保留全部 105 组结果摘要，网页还可展开原始 Cypher、每次计时和执行计划。
"""
(out/(name+'.md')).write_text(md)

# A self-contained HTML file, including the text of all original queries.
markup=subprocess.check_output(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md.encode()).decode()
markup=re.sub(r'<h1.*?</h1>','',markup,1)
markup=re.sub(r'<colgroup>.*?</colgroup>','',markup,flags=re.S)
markup=markup.replace('<table>', '<div class="scroll"><table>').replace('</table>','</table></div>')
for i in range(1,6):
    markup=re.sub(r'<h2[^>]*>0'+str(i),f'<h2 id="s{i}">0{i}',markup)
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj 0.8-J11 · 21 条查询与交替复测</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#142e41;background:#f5f7f8;font:16px/1.75 -apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;font-variant-numeric:tabular-nums}header{background:#102e42;color:white;padding:36px 0 44px}header div,main,nav div{width:min(1350px,92vw);margin:auto}header small{letter-spacing:.13em;color:#80e5cf}h1{margin:.2em 0;font-size:clamp(1.55rem,4vw,2.6rem)}.kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:20px;margin:24px 0 0}.kpis p{border-left:2px solid #39c8ae;padding-left:16px;margin:0;font-size:.86rem;color:#cfdfef}.kpis b{display:block;font-size:1.75rem;line-height:1.4;color:white}nav{background:white;box-shadow:0 2px 8px #002b4012;position:sticky;top:0;z-index:3}nav div{display:flex;overflow:auto;gap:20px}nav a{padding:12px 0;white-space:nowrap;font-weight:600;color:#12577b;text-decoration:none}main{padding:20px 0 65px}h2{font-size:1.35rem;margin-top:2em;scroll-margin-top:65px;border-top:1px solid #d1dde6;padding-top:.85em}li{margin:.7em 0}p,li{max-width:1050px}.scroll{overflow:auto;border:1px solid #d9e3ea;border-radius:10px;margin:20px 0}table{width:100%;border-collapse:separate;border-spacing:0;font-size:14px;white-space:nowrap}th,td{background:white;padding:8px 10px;border-bottom:1px solid #e0e9ee;text-align:right}th{background:#e0ebf1;font-weight:600;color:#29506a}td:first-child,th:first-child{text-align:left;position:sticky;left:0;box-shadow:2px 0 #e0e9ee}tr:hover td{background:#e7f6f5}td.faster{color:#006853}td.slower{color:#9a4323}details{background:white;border:1px solid #d1dde6;border-radius:9px;margin:8px 0}summary{padding:12px 16px;cursor:pointer;font-weight:600}summary span{float:right;color:#216280;font-size:14px}details[open]>summary{background:#e0ebf1}details details{margin:10px}pre{white-space:pre-wrap;overflow-wrap:anywhere;max-height:590px;overflow:auto;margin:10px;padding:15px;background:#f1f6fa;color:#244154;border-radius:7px;font:13px/1.55 ui-monospace,monospace}code{font-family:ui-monospace,monospace}button,select{background:white;padding:8px 13px;color:#183d56;border-radius:8px;border:1px solid #c9d9e3;margin:6px 6px 8px 0;cursor:pointer;font-size:15px}button.active{background:#14526b;color:white}.bar{display:grid;grid-template-columns:58px 1fr 1fr 84px;align-items:center;gap:1px;width:100%;color:#14425a;text-decoration:none;padding:4px 6px;border-bottom:1px solid #e4ebef;font-size:14px}.bar i{height:11px;border-radius:2px}.bar .neg{background:#168671;justify-self:end}.bar .pos{background:#c4693a;border-left:1px solid #b5c6d0}.bar strong{text-align:right}.bar:hover{background:#e9f0f4}#plot{background:linear-gradient(90deg,white 48%,#f6f9fb 100%);padding:10px;border:1px solid #d6e1e9;border-radius:10px}details:target{scroll-margin-top:72px;border-color:#21a497}@media(max-width:680px){summary span{display:block;float:none}body{font-size:15px}td:first-child,th:first-child{max-width:130px;white-space:normal}td,th{padding:8px}nav a{font-size:14px}header{padding:24px 0}}
.downloads{padding:12px 0 0;display:flex;flex-wrap:wrap;gap:10px}.downloads a{color:#135453;font-size:14px;font-weight:600}details pre{overflow:auto}#chart a:focus-visible{outline:2px solid #125c93}</style>
<header><div><small>PGADJ &nbsp; / &nbsp; 0.8-J11 &nbsp; · &nbsp; POSTGRESQL 18.7</small><h1>通用图查询与 SF1 热测</h1>静态只读 · 21 条查询 · 105 组输入 · 仅热缓存<div class="kpis">"""
for label,v in [('交替复测时延变化',p(total['change_ABBA_pct'])),('交替复测更快',str(wins('change_ABBA_pct'))+' / 21'),('正式热测均值',fmt(total['J11_ms'])+' ms'),('较历史 Block 更快',str(nblock)+' / 21'),('主测与交替校验','3,150')]:
    html+=f'<p>{label}<b>{v}</b></p>'
html+='</div></div></header><nav><div>'+''.join(f'<a href="#s{i}">{v}</a>' for i,v in enumerate(['逐条比较','优化与归因','事务更新','语言与验收','方法与限制','查询和计划'],1))+'</div></nav><main>'
chart="""<section id="chart"><h3>每条查询比 J10 快了多少</h3><div><button class="active" onclick="plot(0)">同库交替复测</button><button onclick="plot(1)">正式热测与留档</button><button onclick="plot(2)">交替复测毫秒差</button></div><div id="caption"></div><div id="plot"></div></section>"""
html+='<div class="downloads"><a href="pgadj-J11.zip" download>源码与证据包</a>　<a href="pgadj-J11-summary.csv" download>逐条汇总 CSV</a>　<a href="pgadj-J11-inputs.csv" download>105 组参数 CSV</a>　<a href="pgadj-J11-tck.csv" download>TCK 逐项清单</a>　<a href="pgadj-J11.md" download>Markdown</a></div>'
html+=markup.replace('<div class="scroll">',chart+'<div class="scroll">',1)
html+='<h2 id="s6">06　查询、时延样本与执行计划</h2><p>展开一条查询后，选择参数组查看原始计时、输出摘要和完整计划。表中参数号以 0 开始。</p>'
for k,title in zip(keys,titles):
    html+=f'<details id="{k}"><summary>{k} · {escape(title)}<span>J11　{fmt(summary[k]["J11_ms"])} ms</span></summary><pre>'+escape(cy[k])+'</pre>'
    for i in range(5):
        z=plans[f'{k}-{i}']
        data=dict(parameters=cases[k][i],answer_sha256=ans[k,i],samples_ms={label:x[k,i] for label,x in series.items()},plan=z)
        html+=f'<details><summary>参数 {i} · {z["Plan"]["Results"]} 行<span>{fmt(median(now[k,i]))} ms</span></summary><pre>'
        html+=escape(json.dumps(data,indent=2,ensure_ascii=False))+'</pre></details>'
    html+='</details>'
html+='</main><script>const values='+json.dumps([[k,v['change_ABBA_pct'],v['change_J10_pct'],v['paired11_ms']-v['paired10_ms']] for k,v in summary.items()])+';'
html+="""function plot(idx){
 document.querySelectorAll('button').forEach((b,j)=>b.classList.toggle('active',idx===j));
 document.getElementById('caption').textContent='← 时延下降　　　　　时延上升 →　　单位为'+(idx===2?'毫秒':'百分比')+'，点击行查看执行计划';
 const series=values.map(v=>[v[0],v[idx+1]]).sort((a,b)=>a[1]-b[1]);
 const scale=Math.max(...series.map(v=>Math.abs(v[1])));
 document.getElementById('plot').innerHTML=series.map(([k,v])=>'<a class="bar" href="#'+k+'" onclick="document.getElementById(this.hash.slice(1)).open=true"><b>'+k+'</b><i class="neg" style="width:'+Math.max(0,-v/scale*100)+'%"></i><i class="pos" style="width:'+Math.max(0,v/scale*100)+'%"></i><strong>'+(v>0?'+':'')+v.toFixed(idx===2?3:1)+(idx===2?'':'%')+'</strong></a>').join('');
}
plot(0);
document.querySelectorAll('td').forEach(c=>{let t=c.textContent.trim();if(/^[+-][0-9.]+%$/.test(t))c.className=t[0]=='-'?'faster':'slower'});
</script></html>"""
assert all('id="s'+str(i)+'"' in html for i in range(1,7))
(out/(name+'.html')).write_text(html)
