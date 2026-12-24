"""Recheck raw SF1 timing evidence, execution plans and five saved baselines."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-J10'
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
for f in ('checksums.txt','checksums-accept.txt'):
    assert 'Bad checksums:  0' in (r/f).read_text()
gates=read(r/'gates.json')
assert len(gates)==16 and sum(map(len,gates.values()))==99 and sum(len(v) for k,v in gates.items() if k>'H')==48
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
baseline=read('../j7/results/bench.json')
assert s['query_sha256']==baseline['query_sha256']
assert all(s['settings'][k]==v for k,v in baseline['settings'].items())
assert all(s['settings'][x]=='on' for x in ('pgadj.enable_trail_batch','pgadj.enable_frontier_paths'))
assert read(r/'storage.json')==read('../j7/results/storage.json')
assert [[v[:2] for v in x] for x in s['rounds']]==[[v[:2] for v in x] for x in baseline['rounds']]
previous=values(baseline,2)
historical=json.load(gzip.open('../j7/results/plans.json.gz'))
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
focus=['IC9','IC6','IC5','IC3']
assert all(plans[f'{k}-{i}']['Plan']['Budget fallbacks']==0 for k in focus for i in range(5))
def write(suffix,rows):
    with (out/f'{name}-{suffix}.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
def sample_ok(v):
    assert v[2]>0 and v[3]==ans[tuple(v[:2])] and v[4]==plans[f'{v[0]}-{v[1]}']['Plan']['Results']

j8=read('../j8/results/bench.json')
prev=values(j8,2)
assert s['query_sha256']==j8['query_sha256']
assert all(s['settings'][k]==v for k,v in j8['settings'].items())
assert s['settings']['pgadj.verify_frontier_estimates']=='off' and s['settings']['pgadj.enable_graph_costs']=='on'
assert [[v[:2] for v in t] for t in j8['rounds']]==[[v[:2] for v in t] for t in s['rounds']]
assert read(r/'storage.json')==read('../j8/results/storage.json')
for i,x in read(r/'properties.json').items():
    assert all(x[k]==read('../j8/results/properties.json')[i][k] for k in ('bytes','ddl'))
extra=read(r/'j9-gates.json')['gates']
assert [len(extra[k]) for k in 'ABCDEFGH']==[15,11,6,4,4,5,5,3]
oldplan=json.load(gzip.open("../j9/results/plans.json.gz"))
j9=read('../j9/results/bench.json')
assert s['query_sha256']==j9['query_sha256']
assert all(s['settings'][k]==v for k,v in j9['settings'].items())
assert [[v[:2] for v in t] for t in j9['rounds']]==[[v[:2] for v in t] for t in s['rounds']]
assert read(r/'storage.json')==read('../j9/results/storage.json')
saved=values(j9,2)
series=dict(J10=now,J9=saved,J8=prev,J7=previous,J4=prior,Block=block)
abba=[read(r/f'abba-{j}.json') for j in range(4)]
assert [z['version'] for z in abba]==['J10','J9','J9','J10']
assert abba[0]['sha256']==abba[3]['sha256']!=abba[1]['sha256']==abba[2]['sha256']
assert abba[1]['sha256']==read('../j9/results/abba-0.json')['sha256']
assert all((z['warm'],z['formal'],len(z['rounds']))==(2,3,5) for z in abba)
ab=[values(z,2) for z in abba]
for k,i,j in [('paired10',0,3),('paired9',1,2)]:
    series[k]={p:ab[i][p]+ab[j][p] for p in pairs}
for f in ('verify','audit','dense','tck'):assert 'Bad checksums:  0' in (r/f'checksums-{f}.txt').read_text()
tck=read(r/'tck.json')['results']
assert len(tck)==36 and all(v['passed'] for v in tck)
ref64=read('review-neo.json')
review=read(r/'review.json')
assert len(review)==len(ref64)==64
for k,v in ref64.items():
    for flag in ('on','off'):
        a=review[k][flag]
        assert ('rows' in a)==('rows' in v) and a.get('rows')==v.get('rows')
extra=read(r/'extra.json')
assert len(extra)>=37
dense=read(r/'dense.json')
assert len(dense)>=20
before=json.load(gzip.open(r/'before-composite-fix.json.gz'))
metrics+=['BFS vertices','Target seeks','Streaming cursors','Limit stops','Pruned columns',
          'Unused edge payloads','Bidirectional searches','Distance answers','TID windows','Shared expressions',
          'Factorized inputs','Vertex heap block runs','Pattern plan hits','Syntax hits','Orders costed','Patterns reordered']
def group(ps):
    z={v+'_ms':mean(median(series[v][p]) for p in ps) for v in series}
    z['change_J9_pct']=100*(z['J10_ms']/z['J9_ms']-1)
    z['change_ABBA_pct']=100*(z['paired10_ms']/z['paired9_ms']-1)
    z['J10_over_Block']=z['J10_ms']/z['Block_ms']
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
def slow(tag):return '、'.join(k for k in keys if summary[k]['J10_ms']>summary[k][tag+'_ms']) or '无'
def repeat(k):
    v=summary[k]
    return v['change_J9_pct']>0 and v['change_ABBA_pct']>0
print('summary',list(total.items())[:11],wins('change_J9_pct'),wins('change_ABBA_pct'),slow('Block'))
def row(k,v):
    return f"| {k} | "+' | '.join(fmt(v[x+'_ms']) for x in series)+f" | {v['change_J9_pct']:+.1f}% | {v['change_ABBA_pct']:+.1f}% | {v['J10_over_Block']:.3f}× |\n"
table='| 查询 | J10 | J9 | J8 | J7 | J4 | Block | 交替 J10 | 交替 J9 | 对 J9 | 交替变化 | J10 / Block |\n|---|'+('---:|'*11)+'\n'
for k,v in agg.items():table+=row({'ALL':'全部','IC':'复杂','IS':'短查询'}[k],v)
for k,name_ in zip(keys,titles):
    table+=row(k+' '+name_,summary[k])
    print(row(k,summary[k]).strip())
def work(k,metric,data=plans):
    return sum(data[f'{k}-{i}']['Plan'][metric] for i in range(5))
def reduction(k,m):
    a,b=work(k,m,oldplan),work(k,m)
    return f'{a:,} → {b:,}'
def deltas(k):
    z=summary[k]
    return f"{z['J9_ms']:.3f} → {z['J10_ms']:.3f} ms，交替复测 {z['change_ABBA_pct']:+.1f}%"
def stat(k,m):return dense[k]['plan'][m]
def ranges(k,field,data):
    nums=[data[f'{k}-{i}']['Plan'][field] for i in range(5)]
    return f"{min(nums):,}–{max(nums):,}"

archived=read('reference/pg.json')
wrong=[k for k in ref64 if 'rows' in ref64[k] and 'rows' in archived[k]['on'] and ref64[k]['rows']!=archived[k]['on']['rows']]
assert len(wrong)==9
assert sum('rows' not in ref64[k] and 'rows' in archived[k]['on'] for k in ref64)==2
assert sum('rows' in ref64[k] and 'rows' not in archived[k]['on'] for k in ref64)==14
def dense_comparison():
    old=[read('reference/dense-'+str(i)+'.json') for i in (1,2,3)]
    text='| 测试 | J9 ms | J10 ms | 检查边 | Dense 叶页 | 点回表 | 边回表 |\n|---|---:|---:|---:|---:|---:|---:|\n'
    for k,topic in [('into_10001','目标有两条边'),('into_10002','目标不存在邻接'),('two_bound_unnamed','判断有无边'),
                    ('limit_one','无序 LIMIT 1'),('anon','匿名边计数'),('named','命名边计数'),('endpoint','读取端点'),
                    ('projected','读取未覆盖的边属性'),('unused_with','未用的顶点属性'),('plain_with','仅传递顶点')]:
        assert all(z[k]['sql']==dense[k]['sql'] for z in old)
        med=median(z[k]['median'] for z in old)
        text+=f"| {topic} | {med:.3f} | {dense[k]['median']:.3f} | "
        vals=[]
        for m in ('Edges examined','Dense leaves','Vertex heap','Edge heap'):
            v=old[0][k]['plan'][m]
            assert all(z[k]['plan'][m]==v for z in old)
            vals.append(f"{v:,} → {stat(k,m):,}")
        text+=' | '.join(vals)+' |\n'
    return text
tid=read(r/'tid.json')
a,b=tid['off'],tid['on']
def measure(label):
    t=extra[label]
    return ' → '.join(fmt(t[flag]['median']) for flag in ('off','on'))
def planrows():
    rows="| 场景 | 关闭 / 开启 ms | 访问边数 | 顶点回表 | 阶段输出行数 | 阶段采样 KiB |\n|---|---:|---:|---:|---:|---:|\n"
    for k,topic in [('reverse_where','终点键来自 WHERE'),('edge_unneeded','边过滤及无用列'),('bound_extra','集合与剩余谓词'),
                    ('fold_and','路径聚合及剩余谓词'),('bfs_one','两跳最短距离'),('factor_parallel','两次独立匹配'),
                    ('factor_disjoint','不同类型分支'),('tid_mixed','空值及变长列'),('order_0','始端先写'),('order_1','终端先写')]:
        rows+=f"| {topic} | {measure(k)} | "
        rows+=' | '.join(' → '.join(str(extra[k][f]['plan'][m]//(1024 if m=='Stage bytes sampled' else 1)) for f in ('off','on')) for m in ('Edges examined','Vertex heap','Rows materialized','Stage bytes sampled'))+' |\n'
    return rows
def p(x):return f"{x:+.1f}%"
nblock=sum(t['J10_over_Block']<1 for t in summary.values())
other=[k for k in keys if k not in ('IC13','IC10')]
def net(a,b,ks):return 100*(sum(summary[k][a+'_ms'] for k in ks)/sum(summary[k][b+'_ms'] for k in ks)-1)
slowback='、'.join(k for k in keys if repeat(k))
header='pgadj 0.8-J10 · 通用图查询与 SF1 热测'
md=f"""# {header}

**同一数据库交替复测，J9 的 {total['paired9_ms']:.3f} ms 降至 J10 的 {total['paired10_ms']:.3f} ms，平均时延下降 {-total['change_ABBA_pct']:.1f}%。** 21 条查询里 {wins('change_ABBA_pct')} 条更快。独立的七轮正式热测为 {total['J10_ms']:.3f} ms，较 J9 留档 {p(total['change_J9_pct'])}，有 {wins('change_J9_pct')} 条更快。两组实验分开计算。

**主要收益来自 IC10 与 IC13。** 去掉这两项后，另外 19 项交替复测变化为 {p(net('paired10','paired9',other))}。两种口径下都变慢的有 {slowback}。J10 相对历史 Neo4j Block 快 {nblock} 项，慢在 {slow('Block')}。J4 的历史均值仍低于 J10，不能由此次结果推出所有通用计划都优于早期专用实现。

## 01　逐条端到端时延

单位为毫秒。每个参数先取正式轮中位数，再对五个参数等权平均。最后两列百分数以各自的 J9 为基准，负数表示耗时下降。比值小于 1 表示 J10 用时更短。交替列使用同一磁盘实例切换二进制，其余 J9、J8、J7、J4、Block 列均为历史数据。

{table}
## 02　哪些工作真的减少了

- **IC13 最短距离**　{deltas('IC13')}。五组计划累计访问的 BFS 顶点 {reduction('IC13','BFS vertices')}，检查的边 {reduction('IC13','Edges examined')}。仅消费距离时可以省掉前驱链。五组全部命中。
- **IC10 兴趣匹配**　{deltas('IC10')}。存在性检查和已知终点查找减少了遍历。检查的边 {reduction('IC10','Edges examined')}，Dense 叶页访问 {reduction('IC10','Dense leaves')}。更多小范围定向查找可以多次访问同一热页，页访问次数和磁盘读次数含义不同。
- **IC14 全部最短路径**　{deltas('IC14')}。BFS 顶点 {reduction('IC14','BFS vertices')}。包含路径权重计算的整条查询仍检查 {work('IC14','Edges examined'):,} 条边。需要继续拆分计时，才能确定枚举、权重计算和属性访问分别占多少。
- **IC12 话题类别**　{deltas('IC12')}。检查的边 {reduction('IC12','Edges examined')}，顶点回表 {reduction('IC12','Vertex heap')}。访问次数没有增加，无法直接归因于更多回表。IC11 的变化为 {deltas('IC11')}。
- **IC5 论坛发帖数**　{deltas('IC5')}。两种比较的方向不同。五组计划仍有 {work('IC5','Edge heap'):,} 次边回表，后续需要单独测量候选范围和边属性过滤。
- **IS7 计划修正**　首次检查时，搜索器忽略了跨两个标签的等值键，经由 9,892 个候选起点扫描每组 {ranges('IS7','Edges examined',before)} 条边。修复后每组读取 1 个起点，检查 {ranges('IS7','Edges examined',plans)} 条边。首次计划保留为 before-composite-fix.json.gz，其计时全部丢弃。

这些计数来自独立的 EXPLAIN ANALYZE，每组记录一次。正式计时和交替计时均包含取回并解码完整结果的时间。所有 105 份计划中，定向查找合计 {total['Target seeks']:,} 次，双向 BFS {total['Bidirectional searches']} 次，模式顺序缓存命中 {total['Pattern plan hits']} 次。批量 TID、公共投影复用及独立分支乘法计数在这些计划中分别命中 {total['TID windows']}、{total['Shared expressions']}、{total['Factorized inputs']} 次。

## 03　高出度图与属性回表

独立测试包含 10,002 个资产、20,000 条出边及平行边。冻结并完成 VACUUM FREEZE 后启用可见性检查。J9 用三个留档实例的中位值，J10 使用本次实例。耗时包含客户端开销。访问计数为 J9 → J10。

{dense_comparison()}
**批量 TID 的局限。** 按属性打散 20,000 个输入，读取两个顶点字段并重复引用一列。直接读取与按 TID 排序分别为 {a['median']:.3f} 和 {b['median']:.3f} ms，变化 {p(100*(b['median']/a['median']-1))}。Heap 块访问段数从 {a['plan']['Vertex heap block runs']:,} 降到 {b['plan']['Vertex heap block runs']:,}，实际点回表均为 {b['plan']['Vertex heap']:,} 次。相邻的回表访问同一块计为一段，不能据此推断物理读次数。{b['plan']['TID windows']} 个窗口中，最大分配 {b['plan']['TID window bytes']:,} 字节。排序和恢复输入顺序的开销在这个热测中没有被抵消。

## 04　独立语义与选路验收

保留原有 99 + 53 项回归。64 个探针与 Neo4j 留档核对，61 个结果相同，3 个作用域错误双方均拒绝。旧版的 9 条错误答案、2 条错误放行以及 14 条原先拒绝的有效输入已在该集合内解决。开关两种路径均核对结果，错误按是否拒绝比较。另执行 {len(extra)} 个专项记录、{len(dense)} 个高出度对照及 36 个真实 openCypher TCK 布尔和空值场景。各组可能覆盖相同能力，不相加为独立覆盖率。

下表用同一进程交替切换对应能力，3 次预热后各取 9 次中位数。小图有 40 个顶点、27 条边。内存为阶段退出前测到的上下文分配量最大值，不包含已经释放的临时对象，无法等同于进程 RSS 峰值。阶段输出行数按各阶段完成后的结果累计。分支合并减少内部组合次数，最终物化行数可以不变。

{planrows()}
小图的最短距离与路径聚合有启动开销。尤其是分组计数即使减少访问，也可能因分配临时工作区而变慢。两种模式次序在搜索后都检查 18 条边。当前搜索最多处理 8 个相连的固定步长模式，缓存仅存语法和经验证的顺序，依然需要重新绑定参数、检查元数据并进行运行时选路。

## 05　范围、证据与复现

- PostgreSQL 18.7，两个绑定 CPU，shared_buffers 1 GiB，work_mem 32 MiB，JIT 和并行查询关闭，fsync 开启。顶点与边保留在普通 Heap 中，NODE、Relationship XD、Dense 三个 Store 的页格式和大小均延续 J9。图的物理索引共 {sum(read(r/'storage.json')[k] for k in ['node','rxd','dense']):,} 字节。沿用两个时间属性 B-tree 及标签索引。两跳和多跳邻接通过原生索引执行。
- SNB SF1 静态只读 21 条，共 105 组参数。固定乱序，3 轮预热与 7 轮正式测试共 1,050 次答案校验。随后依次切换 J10、J9、J9、J10，每段 2 轮预热、3 轮正式，2,100 次额外校验。交替列对同版本每组 6 个正式样本取中位数。校验按归档脚本统一列顺序、并列项及无序集合。
- J9、J8、J7 使用相同模板和顺序。J4 与 Neo4j Community 2026.11.0 Block 复用既有 33 项混排的对应 21 项，分别 7 和 3 轮。Block 使用本机 Bolt、1 GiB 页缓存和 1 GiB 堆上限。协议、属性索引、混排和执行方式不同。跨库对比只说明这套查询的端到端表现。
- 本次覆盖静态只读查询。未验证写入流、并发吞吐、冷读或全部 openCypher 语义，不属于 LDBC 认证。TCK 固定版本为 007895aff5f33097d67b2e48a0a2babd6bd18590。只选取无需图状态、结果可用布尔值和 null 表示的普通场景。
- 源码包 tests/j10/README.md 包含复现步骤及边界。report.py 从归档校验摘要并生成这份报告。网页附每条原始查询、105 份执行计划与时延样本，CSV 参数序号从 0 开始。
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
<title>pgadj 0.8-J10 · 21 条查询与交替复测</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#142e41;background:#f5f7f8;font:16px/1.75 -apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;font-variant-numeric:tabular-nums}header{background:#102e42;color:white;padding:36px 0 44px}header div,main,nav div{width:min(1350px,92vw);margin:auto}header small{letter-spacing:.13em;color:#80e5cf}h1{margin:.2em 0;font-size:clamp(1.55rem,4vw,2.6rem)}.kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:20px;margin:24px 0 0}.kpis p{border-left:2px solid #39c8ae;padding-left:16px;margin:0;font-size:.86rem;color:#cfdfef}.kpis b{display:block;font-size:1.75rem;line-height:1.4;color:white}nav{background:white;box-shadow:0 2px 8px #002b4012;position:sticky;top:0;z-index:3}nav div{display:flex;overflow:auto;gap:20px}nav a{padding:12px 0;white-space:nowrap;font-weight:600;color:#12577b;text-decoration:none}main{padding:20px 0 65px}h2{font-size:1.35rem;margin-top:2em;scroll-margin-top:65px;border-top:1px solid #d1dde6;padding-top:.85em}li{margin:.7em 0}p,li{max-width:1050px}.scroll{overflow:auto;border:1px solid #d9e3ea;border-radius:10px;margin:20px 0}table{width:100%;border-collapse:separate;border-spacing:0;font-size:14px;white-space:nowrap}th,td{background:white;padding:8px 10px;border-bottom:1px solid #e0e9ee;text-align:right}th{background:#e0ebf1;font-weight:600;color:#29506a}td:first-child,th:first-child{text-align:left;position:sticky;left:0;box-shadow:2px 0 #e0e9ee}tr:hover td{background:#e7f6f5}td.faster{color:#006853}td.slower{color:#9a4323}details{background:white;border:1px solid #d1dde6;border-radius:9px;margin:8px 0}summary{padding:12px 16px;cursor:pointer;font-weight:600}summary span{float:right;color:#216280;font-size:14px}details[open]>summary{background:#e0ebf1}details details{margin:10px}pre{white-space:pre-wrap;overflow-wrap:anywhere;max-height:590px;overflow:auto;margin:10px;padding:15px;background:#f1f6fa;color:#244154;border-radius:7px;font:13px/1.55 ui-monospace,monospace}code{font-family:ui-monospace,monospace}button,select{background:white;padding:8px 13px;color:#183d56;border-radius:8px;border:1px solid #c9d9e3;margin:6px 6px 8px 0;cursor:pointer;font-size:15px}button.active{background:#14526b;color:white}.bar{display:grid;grid-template-columns:58px 1fr 1fr 84px;align-items:center;gap:1px;width:100%;color:#14425a;text-decoration:none;padding:4px 6px;border-bottom:1px solid #e4ebef;font-size:14px}.bar i{height:11px;border-radius:2px}.bar .neg{background:#168671;justify-self:end}.bar .pos{background:#c4693a;border-left:1px solid #b5c6d0}.bar strong{text-align:right}.bar:hover{background:#e9f0f4}#plot{background:linear-gradient(90deg,white 48%,#f6f9fb 100%);padding:10px;border:1px solid #d6e1e9;border-radius:10px}details:target{scroll-margin-top:72px;border-color:#21a497}@media(max-width:680px){summary span{display:block;float:none}body{font-size:15px}td:first-child,th:first-child{max-width:130px;white-space:normal}td,th{padding:8px}nav a{font-size:14px}header{padding:24px 0}}
</style>
<header><div><small>PGADJ &nbsp; / &nbsp; 0.8-J10 &nbsp; · &nbsp; POSTGRESQL 18.7</small><h1>通用图查询与 SF1 热测</h1>静态只读 · 21 条查询 · 105 组输入 · 仅热缓存<div class="kpis">"""
for label,v in [('交替复测时延变化',p(total['change_ABBA_pct'])),('交替复测更快',str(wins('change_ABBA_pct'))+' / 21'),('正式热测均值',fmt(total['J10_ms'])+' ms'),('较历史 Block 更快',str(nblock)+' / 21'),('端到端答案校验','3,150')]:
    html+=f'<p>{label}<b>{v}</b></p>'
html+='</div></div></header><nav><div>'+''.join(f'<a href="#s{i}">{v}</a>' for i,v in enumerate(['逐条比较','执行计数','回表开销','独立验收','方法与限制','查询和计划'],1))+'</div></nav><main>'
chart="""<section id="chart"><h3>每条查询比 J9 快了多少</h3><div><button class="active" onclick="plot(0)">同库交替复测</button><button onclick="plot(1)">正式热测与留档</button><button onclick="plot(2)">交替复测毫秒差</button></div><div id="caption"></div><div id="plot"></div></section>"""
html+=markup.replace('<div class="scroll">',chart+'<div class="scroll">',1)
html+='<h2 id="s6">06　查询、时延样本与执行计划</h2><p>展开一条查询后，选择参数组查看原始计时、输出摘要和完整计划。表中参数号以 0 开始。</p>'
for k,title in zip(keys,titles):
    html+=f'<details id="{k}"><summary>{k} · {escape(title)}<span>J10　{fmt(summary[k]["J10_ms"])} ms</span></summary><pre>'+escape(cy[k])+'</pre>'
    for i in range(5):
        z=plans[f'{k}-{i}']
        data=dict(parameters=cases[k][i],answer_sha256=ans[k,i],samples_ms={label:x[k,i] for label,x in series.items()},plan=z)
        html+=f'<details><summary>参数 {i} · {z["Plan"]["Results"]} 行<span>{fmt(median(now[k,i]))} ms</span></summary><pre>'
        html+=escape(json.dumps(data,indent=2,ensure_ascii=False))+'</pre></details>'
    html+='</details>'
html+='</main><script>const values='+json.dumps([[k,v['change_ABBA_pct'],v['change_J9_pct'],v['paired10_ms']-v['paired9_ms']] for k,v in summary.items()])+';'
html+="""function plot(idx){
 document.querySelectorAll('button').forEach((b,j)=>b.classList.toggle('active',idx===j));
 document.getElementById('caption').textContent='← 时延下降　　　　　时延上升 →　　单位为'+(idx===2?'毫秒':'百分比')+'，点击行查看执行计划';
 const series=values.map(v=>[v[0],v[idx+1]]).sort((a,b)=>a[1]-b[1]);
 const scale=Math.max(...series.map(v=>Math.abs(v[1])));
 document.getElementById('plot').innerHTML=series.map(([k,v])=>'<a class="bar" href="#'+k+'" onclick="document.getElementById(this.hash.slice(1)).open=true"><b>'+k+'</b><i class="neg" style="width:'+Math.max(0,-v/scale*100)+'%"></i><i class="pos" style="width:'+Math.max(0,v/scale*100)+'%"></i><strong>'+(v>0?'+':'')+v.toFixed(idx===2?3:1)+(idx===2?'':'%')+'</strong></a>').join('');
}
plot(0);
document.querySelectorAll('td').forEach(c=>{let t=c.textContent.trim();if(t.endsWith('%'))c.className=t[0]=='-'?'faster':'slower'});
</script></html>"""
assert all('id="s'+str(i)+'"' in html for i in range(1,7))
(out/(name+'.html')).write_text(html)
