"""Recheck raw SF1 timing evidence, execution plans and four saved baselines."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-J9'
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
oldplan=json.load(gzip.open('../j8/results/plans.json.gz'))
verify=read(r/'estimates.json')
assert len(verify)==20 and 'Bad checksums:  0' in (r/'checksums-audit.txt').read_text()
metrics+=['Frontier alternatives','Cost rejections','Batch reuse hits','Batch fills','Existence probes','TopK replacements','Pattern edges']
def ms(x):return f'{x:.3f}'
def err(a,b):
    a,b=max(1,a),max(1,b)
    return max(a/b,b/a)
def qerr(data):
    return [err(p['Plan']['Actual Rows'],p['Plan']['Plan Rows']) for p in data.values()]
def frontier(data):
    return [err(x['Verified forward edges'],data[k]['Plan']['Estimated forward edges']) for k,x in verify.items()]
def group(ps):
    means=[mean(median(data[p]) for p in ps) for data in (now,prev,previous,prior,block)]
    return dict(zip(('J9_ms','J8_ms','J7_ms','J4_ms','Block_ms'),means),
        **{'J9_over_'+k:means[0]/x for k,x in zip(['J8','J7','J4','Block'],means[1:])},
        **{m:sum(plans[f'{k}-{i}']['Plan'][m] for k,i in ps) for m in metrics})
summary={k:group([p for p in pairs if p[0]==k]) for k in keys}
groups={k:group([p for p in pairs if p[0].startswith(k)]) for k in ['IS','IC']}
total=groups['ALL']=group(pairs)
groups['frontier']=group([p for p in pairs if p[0] in focus])
wins=[sum(v['J9_over_'+b]<1 for v in summary.values()) for b in ['J8','J7','J4','Block']]
write('summary',[dict(query=k,**v) for k,v in list(summary.items())+list(groups.items())])
details=[]
for k,i in pairs:
    p=plans[f'{k}-{i}']['Plan']
    assert p['Verified sources']==0
    t=verify.get(f'{k}-{i}',{})
    if t:assert t['Estimated forward edges']==p['Estimated forward edges'] and t['Verified sources']==p['Frontier rows']
    details.append(dict(query=k,case=i,**group([(k,i)]),plan_rows=p['Plan Rows'],cost=p['Total Cost'],
                   output_qerror=err(p['Plan Rows'],p['Actual Rows']),exact_forward=t.get('Verified forward edges',''),
                   path=p['Graph path'],decisions=p['Graph decisions'],ops=p['Operators'],answer_sha256=ans[k,i]))
write('inputs',details)
def table(k,v):
    return f"| {k} | "+' | '.join(ms(v[x+'_ms']) for x in ('J9','J8','J7','J4','Block'))+f" | {100*(v['J9_over_J8']-1):+.1f}% | {v['J9_over_Block']:.3f}× |\n"
for k,v in list(summary.items())+list(groups.items()):print(table(k,v).strip())
def abtest(label,names):
    z=read(r/(label+'.json'))
    assert len(z)==4
    ts=defaultdict(list)
    for idx,rd in enumerate(z):
        assert {tuple(x['off'][:2]) for x in rd}=={(k,i) for k in names for i in range(5)}
        for pair in rd:
            assert pair['on'][:2]==pair['off'][:2]
            for mode,x in pair.items():
                sample_ok(x)
                if idx:ts[mode,x[0],x[1]].append(x[2]/1e6)
    rows=''
    for k in names:
        a,b=([median(ts[m,k,i]) for i in range(5)] for m in ('off','on'))
        wins=sum(y<x for x,y in zip(a,b))
        rows+=f'| {k} | {ms(mean(a))} | {ms(mean(b))} | {mean(a)/mean(b):.2f}× | {wins}/5 |\n'
    print(label,rows)
    return rows
frows=abtest('frontier',focus)
brows=abtest('reuse',['IC10','IC12','IC14'])
seen=defaultdict(set)
samples=defaultdict(list)
for j in range(4):
    z=read(r/f'abba-{j}.json')
    v=z['version']
    assert v==['J9','J8','J8','J9'][j] and len(z['rounds'])==18
    seen[v].add(z['sha256'])
    for idx,rd in enumerate(z['rounds']):
        assert len(rd)==25
        for x in rd:
            sample_ok(x)
            if idx>=3:samples[v,x[0],x[1]].append(x[2]/1e6)
assert len(seen['J8'])==len(seen['J9'])==1 and seen['J8']!=seen['J9']
abba=''
for k in ['IS4','IC6','IC8','IS3','IC9']:
    x,y=([median(samples[v,k,i]) for i in range(5)] for v in ['J8','J9'])
    abba+=f'| {k} | {ms(mean(x))} | {ms(mean(y))} | {mean(y)-mean(x):+.3f} | {100*(mean(y)/mean(x)-1):+.1f}% | {sum(b<a for a,b in zip(x,y))}/5 |\n'
print(abba)
qe8,qe9=qerr(oldplan),qerr(plans)
fe8,fe9=frontier(oldplan),frontier(plans)
def diff(k):return summary[k]['J8_ms']-summary[k]['J9_ms']
print('Qerr',median(qe8),median(qe9),median(fe8),median(fe9),max(fe9),'wins',wins)
def countvalues(field):return len(set(p['Plan'][field] for p in plans.values()))
def nums(k):return [x for x in verify if x.startswith(k+'-')]
def ferr(k,d):return [err(verify[t]['Verified forward edges'],d[t]['Plan']['Estimated forward edges']) for t in nums(k)]
def visits(k,d):return sum(d[f'{k}-{i}']['Plan']['Edges examined'] for i in range(5))


md=f"""# pgadj 0.8-J9 · 通用图优化器与 SF1 静态只读热测

**21 条查询的等权时延由 J8 的 {total['J8_ms']:.3f} ms 降到 J9 的 {total['J9_ms']:.3f} ms，下降 {100*(1-total['J9_over_J8']):.1f}%。** 同一套查询的历史 Neo4j Block 平均为 {total['Block_ms']:.3f} ms。J9 分别有 {wins[0]}、{wins[1]}、{wins[2]}、{wins[3]} 条查询快于 J8、J7、J4、Block。

**收益集中在重复展开。** IC10 和 IC12 平均每次分别节省 {diff('IC10'):.3f} ms、{diff('IC12'):.3f} ms，合计占 21 项净节省的 {100*(diff('IC10')+diff('IC12'))/sum(map(diff,keys)):.1f}%。J8 已优化的 IC3、IC5、IC6、IC9 四项平均从 {groups['frontier']['J8_ms']:.3f} ms 变为 {groups['frontier']['J9_ms']:.3f} ms。原生存储格式和索引字节数未变。

## 01　端到端时延

每组参数取正式轮时延的中位数，五组取算术平均，查询之间等权。耗时比小于 1 表示 J9 较快。J8 一列为冻结的历史全量基线，后文另列同库复测。

| 范围 | J9 ms | J8 ms | J7 ms | J4 ms | Block ms | 对 J8 变化 | J9 / Block |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for k,t in [('ALL','全部 21 项'),('IS','7 项短查询'),('IC','14 项复杂查询'),('frontier','四项重点')]:md+=table(t,groups[k])
md+="""
| 查询 | J9 ms | J8 ms | J7 ms | J4 ms | Block ms | 对 J8 变化 | J9 / Block |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for k,t in zip(keys,titles):md+=table(k+' '+t,summary[k])
md+='\nJ9 慢于历史 Block 的项目为 '+ '、'.join(k for k in keys if summary[k]['J9_over_Block']>1)+'。当前耗时最高的三项为 '+ '、'.join(sorted(keys,key=lambda k:-summary[k]['J9_ms'])[:3])+'。\n'
md+=f"""
## 02　同库复测与消融

### 复查历史变慢的三项

沿用同一磁盘数据、索引与配置，在 PostgreSQL 停库后切换扩展二进制。按 J9、J8、J8、J9 分四个区块执行。每个区块重启、预热 3 轮、正式测 15 轮。每个版本每组参数有 30 个正式样本。IS3、IC9 为附加参照，复测不替换全量历史基线。

| 查询 | J8 ms | J9 ms | J9 减 J8 ms | 变化 | J9 较快组 |
|---|---:|---:|---:|---:|---:|
{abba}
### 重复展开与成员集合复用

仅切换 pgadj.enable_trail_batch，比较同一 J9 实例的开关差异。该开关也控制分组路径批处理。以下三项未使用分组计数。每组预热 1 对、正式 3 对，交替顺序。表内倍数为关闭时延除以开启时延。

| 查询 | 关闭 ms | 开启 ms | 倍数 | 开启较快组 |
|---|---:|---:|---:|---:|
{brows}
| 查询 | J8 检查边数 | J9 检查边数 | 邻接复用命中 | 存在性集合探测 |
|---|---:|---:|---:|---:|
"""
for k in ['IC10','IC12','IC14']:
    md+=f"| {k} | {visits(k,oldplan):,} | {visits(k,plans):,} | {summary[k]['Batch reuse hits']:,} | {summary[k]['Existence probes']:,} |\n"
md+=f"""
检查边数为五份 EXPLAIN ANALYZE 之和，包含采样工作。缓存命中可以省去邻接存储读取，执行器仍需处理重复输出和路径语义。

### 启用整组图访问规则的收益

仅切换 pgadj.enable_frontier_paths，其他设置保持一致。这里包含 J8 已有算法、规范化后可选的访问路径和预算保护。该消融不能单独归因于 J9 的成本模型，也无法证明所选方案是所有可行路径中的最快者。

| 查询 | 关闭 ms | 开启 ms | 倍数 | 开启较快组 |
|---|---:|---:|---:|---:|
{frows}
## 03　估算质量与实际选路

- PostgreSQL 输出行数现在有 {countvalues('Plan Rows')} 种估计值、{countvalues('Total Cost')} 种总成本。J8 的 105 份计划均为 1,000 行、成本 10。按输出行数计算的中位 Q-error 从 {median(qe8):.2f} 降到 {median(qe9):.2f}，最差仍为 {max(qe9):.0f}。IS7 的稀疏可选分支尤其容易高估。
- 另外核对 20 组首跳候选量。中位 Q-error 从 {median(fe8):.3f} 降到 {median(fe9):.3f}，最大误差倍数从 {max(fe8):.3f} 变为 {max(fe9):.3f}。中位改善，尾部误差仍需治理。估算值和实际值先各自取至少 1，再用较大值除以较小值。
- 真实首跳边数由单独的诊断执行获得。开启 pgadj.verify_frontier_estimates 后用同一快照、方向和边类型对全部起点计数，保留重复起点，不把实测值交给决策器。正式轮关闭此开关。J8 使用归档估计对照同组首跳实测计数。
- 下表为每项 5 组输入的统计。四项均无预算回退。反向路径按已读取的小侧边数估算，范围路径结合 PostgreSQL 统计量与 TopK 早停估算。图内部成本以相对工作量计，不能把它当作毫秒或与 PostgreSQL 外层成本直接相加。

| 查询 | 5 组选路 | J8 中位误差倍数 | J9 中位误差倍数 | J9 最差 | 实测正向首跳总边数 |
|---|---|---:|---:|---:|---:|
"""
for k,t in zip(focus,['按序范围展开','反向键展开','边范围过滤','反向集合展开']):
    md+=f"| {k} | {t} | {median(ferr(k,oldplan)):.3f} | {median(ferr(k,plans)):.3f} | {max(ferr(k,plans)):.3f} | {sum(verify[x]['Verified forward edges'] for x in nums(k)):,} |\n"


md+="""
## 04　J9-A 至 J9-H 的交付边界

| 阶段 | 改动 | 新增验收 |
|---|---|---:|
| A　值和绑定 | Map 按键规范化，修复等值、空值和去重。支持 MAX、WITH 与 RETURN 的 SKIP。空输入也检查函数名和参数数量 | 15 |
| B　表达式 | 规范化安全的布尔恒等式、绑定变量的 OR 与 IN、文本等值起点、投影别名和属性排序。按绑定槽判断依赖 | 11 |
| C　图模式 | 同一 MATCH 内的固定匿名链拆成单边，保留已绑定顶点和同一条路径的边排除集合。命名路径、变长和可选链有保守边界 | 6 |
| D　访问与聚合 | 边范围可返回明细和检查剩余条件。可选路径分组支持携带键属性和多个等价计数。DISTINCT 等不满足证明的情形走通用展开 | 4 |
| E　统计 | 按方向和关系类型最多采 12 个起点，每点至多 4,096 条。读取 ANALYZE 的常见值、直方图、索引规模。单独测真实首跳 | 4 |
| F　成本 | SQL 层按常量 AST 估算输出和工作量。可候选的 WITH 查询提交正向和自适应两条 CustomPath。执行期比较正向、反向、点有序范围与边范围，按合法性和成本选择 | 5 |
| G　通用执行 | TopK 用堆维护最差行。固定起点避免小数组分配。重复邻接按阶段复用，单边存在性谓词可缓存成员集合。行输出、重边、边排除和谓词仍逐次处理 | 5 |
| H　回归 | 复合谓词、无命中和可选范围回归，另跑完整 SF1 与开关对照 | 3 |

**152 项验收通过。** 保留 J8 的 99 项，增加上述 53 项。直接编译和 PGXS 独立构建均通过。供应网络图包含 40 个资产、19 条运输关系与 8 条使用关系。J8 审查中 11 对等价查询有 9 对出现优化丢失。J9 的 11 对都保留预期访问路径或过滤行为，两个写法的答案与 Neo4j 留档一致。8 个语义探针全部一致。该样本有意覆盖已知边界，不代表所有 Cypher 查询。

### 与 Neo4j 的相似点和差距

- 两者均可对图模式、属性条件、访问方向和集合操作做通用优化。pgadj 在 C 执行器中直接读 NODE、Relationship XD、Dense。点和边的事实数据仍存 PostgreSQL heap，属性候选可以使用部分 B-tree。没有按查询编号、业务标签名或文本哈希进行算子分派。
- J9 的图模式表示限于绑定后的局部路径，合法候选受 WITH、可选语义、路径是否命名及预算约束。SQL 层的工作量先验包含经验常数，运行时在实际起点集合形成后细化。标签总数供诊断，尚无跨类型相关性模型。当前未实现 Neo4j IDP 式全局规划、任意模式连接顺序枚举、完整 Cypher 或通用的无用列消除。
- EXPLAIN 中的 Operators 混合了绑定标记和运行时算子。Graph decisions 记录候选工作量、拒绝原因、命中方案和部分实际计数。只在合法候选之间比较。总成本没有按实际毫秒校准，图内候选也未分别向 PostgreSQL 暴露为独立扫描节点。预备语句仍在执行时解析和绑定 Cypher。
- 纯 C 链路限定为六参数 pgadj.cypher_native。旧版专用接口保留兼容。运行环境仍要求管理员、冻结图、主库和非 SERIALIZABLE 快照。

## 05　结果解释与后续

1. 历史全量里 IS4、IC6、IC8 略慢。换用同一数据、交替版本复测时，三项均未重现同方向差异。复测样本只含五项，不能替代完整混排。IC14 的复用开关对照也没有稳定收益。
2. 性能工作优先看 IC14 的全最短路径和后续权重计算、IC5 的大候选范围、IC12 的属性与去重、IC13 的双向搜索。应以通用算子进行试验。J9 虽有 16 项快于 J4，等权均值仍高于 J4，少数长查询主导了均值。
3. 估算工作优先处理可选路径分支及变长度数偏斜，建立类型与属性的联合分布。将当前局部模式逐步扩展为带等价性和行数语义的全局候选搜索。

## 06　复现实验

- PostgreSQL 18.7，2 vCPU，8 GiB 上限，shared_buffers 1 GiB，work_mem 32 MiB，关闭 JIT 和并行查询。本轮仅热测。31 个文件通过源校验。盘上 3,181,724 个顶点和 17,256,038 条边，三套 Store 与 J8 等大，属性索引 DDL 及大小一致。停库检查 403,513 个块，坏校验和为零。
- 7 条 IS、14 条 IC，每条 5 组，两阶段合计 315 次预热、735 次正式读取。每次从客户端 EXECUTE 到解码完整结果计时。独立执行的 EXPLAIN、诊断首跳、摘要校验均不计入。1,050 次答案与冻结参考一致，沿用 IS4 列顺序、IS7 与 IC14 并列项、IC1 和 IC12 无序集合等归一规则。
- J8、J7 的模板、输入顺序和轮次一致。J4 和 Neo4j Community 2026.11.0 Block 使用归档的 33 项混排中相应 21 项，分别为 7 轮与 3 轮正式时延。Block 通过本机 Bolt，1 GiB 页缓存、1 GiB 最大堆。客户端协议、批次、属性索引和执行方式有差异。跨库数据描述端到端时延，无法单独归因于物理索引。
- 此为 LDBC SNB SF1 静态只读子集。不包含更新流、并发吞吐、冷读、12 项自定义遍历或官方认证。CSV 中参数编号从 0 开始，网页从第 1 组开始。源码包内 tests/j9 提供测试脚本、日志、原始时延、开关对照、105 份计划及校验代码。
"""
(out/(name+'.md')).write_text(md)

css='\n*{box-sizing:border-box}html{background:#f7f9fb;color:#182f41;font:16px/1.75 system-ui,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}body{margin:0}main{max-width:1160px;margin:auto;padding:0 36px 64px}\nnav{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:20px 0 37px}a{color:#006961;text-underline-offset:3px}nav a{background:#e4f1f0;border-radius:6px;padding:6px 12px;text-decoration:none;font-size:14px;font-weight:560}nav a:last-child{background:#174464;color:white}nav a:hover{box-shadow:0 0 0 2px #087d72}\n.eyebrow{color:#0b7361;font:bold 13px/1.3 ui-monospace,monospace;letter-spacing:.12em}h1{font-size:clamp(25px,3.6vw,40px);line-height:1.33;letter-spacing:-.03em;margin:14px 0 25px}h2{margin:40px 0 12px;font-size:23px}p,li{max-width:92ch}ul{padding-left:21px}li{margin-bottom:12px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:26px}.metrics div{border:1px solid #d5e2e6;border-top:3px solid #347495;background:white;padding:16px 20px;border-radius:8px;color:#445d70;font-size:14px}.metrics div:first-child{border-top-color:#008775}.metrics div:last-child{border-top-color:#c07122}.metrics b{font-size:clamp(21px,2.6vw,32px);display:block;color:#102f49}.metrics small{font-size:14px}\n.grid{border:1px solid #d4e0e5;border-radius:9px;overflow-x:auto;background:white;margin:16px 0}table{width:100%;font-size:14px;border-collapse:collapse}td,th{padding:10px 12px;text-align:right;white-space:nowrap}td:first-child,th:first-child{position:sticky;left:0;text-align:left;font-weight:650;background:inherit}th{background:#19394d!important;color:white;font-size:13px}tr{background:white}tr:nth-child(even){background:#f2f7fa}tr:hover{background:#e0f1f0}td:nth-child(4){font-weight:600}details{border:1px solid #d7e2e8;border-radius:7px;background:white;padding:9px 15px;margin:7px 0;scroll-margin:15px}summary{font-weight:650;cursor:pointer}summary span{float:right;font:14px/2 ui-monospace,monospace;color:#246470}pre{background:#112e40;color:#e5f4f7;font:13px/1.6 ui-monospace,monospace;white-space:pre-wrap;overflow-wrap:anywhere;padding:18px;border-radius:6px;max-height:480px;overflow:auto}details:target{border-color:#118a7d}\n@media(max-width:750px){main{padding:0 14px 36px}.metrics{grid-template-columns:repeat(2,1fr);gap:8px}.metrics div{padding:10px}.metrics small{font-size:12px}nav{padding-bottom:23px}nav a{font-size:13px;padding:4px 7px}summary span{font-size:12px}td,th{padding:10px 8px}}\n@media print{body{background:white}nav,details{display:none}main{padding:0}.grid{overflow:visible}td,th{padding:5px;font-size:10px}tr,section{break-inside:avoid}}\n'

body=subprocess.run(["pandoc","-f","gfm","-t","html","--wrap=none"],input=md,text=True,
                    capture_output=True,check=True).stdout
body=re.sub(r"<colgroup>.*?</colgroup>","",body,flags=re.S)
body=body.replace("<table>",'<div class="grid"><table>').replace("</table>","</table></div>")
cards='<section class="metrics">'
for caption,num,remark in [('只读模板','21 / 21','7 条短查询 · 14 条复杂查询'),
       ('原生计划','105 / 105','C CustomScan'),
       ('逐次验证','1,050 / 1,050','含 315 次预热'),
       ('热测低于 J8',f'{wins[0]} / 21','逐项等权 · 历史对照')]:
    cards+=f"<div>{caption}<b>{num}</b><small>{remark}</small></div>"
body=body.replace('</h1>','</h1>'+cards+'</section>',1)
nav=''.join(f'<a href="{name}{suffix}">{label}</a>' for label,suffix in [
    ('源码和证据包','.zip'),('逐项 CSV','-summary.csv'),('105 组明细','-inputs.csv'),('Markdown','.md')])
chart='<div class="compare"><label for="mode">逐项耗时比</label><select id="mode"><option>相对 J8 历史</option><option>相对 J7 历史</option><option>相对 J4 历史</option><option>相对 Block 历史</option></select>'
chart+='<p>按耗时比从大到小排列。中线为 1×，使用对数刻度。向左为 J9 更快，向右为 J9 更慢。点击查询名可查看计划。</p>'
import math
for j,field in enumerate(('J9_over_J8','J9_over_J7','J9_over_J4','J9_over_Block')):
    chart+='<section class="series"'+(' hidden' if j else '')+'>'
    scale=max(abs(math.log(v[field])) for v in summary.values())
    for k in sorted(keys,key=lambda k:-summary[k][field]):
        ratio=summary[k][field]
        w=50*abs(math.log(ratio))/scale
        offset=50-w if ratio<1 else 50
        color='#087f73' if ratio<1 else '#b86132'
        chart+=f'<div class="run"><a href="#row-{k}">{k}</a><span><i style="background:{color};left:{offset:.2f}%;width:{w:.2f}%"></i></span><b>{ratio:.3f}×</b></div>'
    chart+='</section>'
body=body.replace('</table></div>','</table></div>'+chart+'</div>',1)
body+='<h2 id="trace">原始查询与实际执行计划</h2><p>每项可展开五组参数。计划在独立校验阶段采集，计时取自正式轮次。</p>'
for k,t in zip(keys,titles):
    body+=f'<details id="row-{k}"><summary>{k} · {t} <span>{ms(summary[k]["J9_ms"])} ms</span></summary>'
    body+='<pre>'+escape(cy[k].strip())+'</pre>'
    for i in range(5):
        p=plans[f'{k}-{i}']['Plan']
        body+=f'<details><summary>第 {i+1} 组 · {p["Results"]} 行 <span>{ms(median(now[k,i]))} ms</span></summary>'
        body+='<pre>'+escape(json.dumps(dict(input=cases[k][i],J9_ms=now[k,i],J8_ms=prev[k,i],J7_ms=previous[k,i],J4_ms=prior[k,i],Block_ms=block[k,i],sha256=ans[k,i],plan=p),
                                         indent=2,ensure_ascii=False))+'</pre></details>'
    body+='</details>'
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj J9 · 21 条只读 Cypher</title><style>"""+css+"""
.compare{border:1px solid #d4e0e5;padding:20px;background:#fff;border-radius:10px}.compare label{font-weight:700}
.compare p{font-size:14px;color:#43586d}.compare select{font:inherit;color:#19475a;padding:5px;margin-left:10px;max-width:94%}
.run{display:grid;grid-template-columns:55px 1fr 82px;align-items:center;font-size:14px;line-height:1.65}
.run b{text-align:right}.run span{position:relative;background:#f5f8fa;height:14px}
.run span:after{content:'';position:absolute;left:50%;height:100%;border-left:1px solid #234}
.run i{position:absolute;height:100%;border-radius:1px;min-width:1px}
@media(max-width:600px){.compare{padding:10px}.compare select{font-size:14px}}
</style><main><nav>"""+nav+'<a href="#trace">执行计划 ↓</a></nav><div class="eyebrow">POSTGRESQL 18.7 &nbsp; / &nbsp; SF1 · STATIC READ</div>'+body+"""</main>
<script>document.querySelector('#mode').addEventListener('change',function(){document.querySelectorAll('.series').forEach((e,i)=>e.hidden=i!==this.selectedIndex)});
document.querySelectorAll('.run a').forEach(a=>a.addEventListener('click',()=>document.getElementById(a.hash.slice(1)).open=true));</script></html>"""
assert page.count('<summary>')==126
(out/(name+'.html')).write_text(page)
