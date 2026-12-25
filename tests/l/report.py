"""Check raw evidence and build a portable report from the supplied files."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-L'
r=Path('results')
def read(path):return json.loads(Path(path).read_text())
s=read(r/'bench.json')
j=read(r/'k-bench.json')
hist=read("../k/results/bench.json")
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
def table(head,rows):
    def line(row):
        return '| '+' | '.join(f'{v:.3f}' if isinstance(v,float) else str(v) for v in row)+' |'
    return '\n'.join([line(head.split()),line(['---']*len(head.split())),*map(line,rows)])+'\n'
def save(label,header,rows):
    with (out/(name+'-'+label+'.csv')).open('w',encoding='utf-8-sig') as f:
        w=csv.writer(f)
        w.writerow(header.split())
        w.writerows(rows)
def ratio(x,y):return f'{(x/y-1)*100:+.1f}%'
old=read(r/'aug.json')
vis=read(r/'visibility.json')
assert old['query_sha256']==j['query_sha256']==s['query_sha256']
cfg=lambda run:{k:v for k,v in run['settings'].items() if k!='label_index_bytes'}
assert cfg(old)==cfg(s)
label_delta=(old['settings']['label_index_bytes']-s['settings']['label_index_bytes'])/1024
assert label_delta==104
vs=[values(run,2) for run in (j,s,old)]
assert len(json.load(gzip.open(r/'aug-plans.json.gz')))==105
assert all(len(v[p])==7 for p in pairs for v in vs)
assert vis['stats']==dict(changed=9892,owners=9892,hot=0,scanned_arcs=0)
assert vis['after'][1:]==[read(r/'storage.json')[f] for f in ('node','rxd','dense')]
reads=[]
for k,t in zip(keys,titles):
    a,b,d=[mean(median(v[k,i]) for i in range(5)) for v in vs]
    reads.append([k,t,a,b,ratio(b,a),d,ratio(d,b)])
aged=json.load(gzip.open(r/'aug-plans.json.gz'))
assert all(x['Plan']['Operators']==aged[k]['Plan']['Operators'] for k,x in plans.items())
def counters(k):
    return [sum(source[f'{k}-{i}']['Plan']['Vertex '+counter] for i in range(5))
            for source in (plans,aged) for counter in ('inline','heap')]
save('reads','query title K_ms L_ms L_vs_K L_old_snapshot_ms old_vs_fresh L_inline L_heap old_inline old_heap',
     [row+counters(row[0]) for row in reads])
ct=[[row[0],*counters(row[0]),row[3],row[5],row[6]]
    for row in reads if row[0] in ('IS3','IC1','IC5','IC8','IC13','IC14')]
assert counters('IC14')==[83892,57,0,83651]
a,b,d=means=[mean(x[i] for x in reads) for i in (2,3,5)]
print('SF1 mean',means)
regressions=[(k,ratio(v,u)) for k,_,u,v,*rest in reads if v>u*1.05]
print('over 5%',regressions)
reg='、'.join(' '.join(p) for p in regressions) or '无'
runs=['L1','K1','K2','L2','K3','L3','L4','K4']
evidence={run:read(r/(run+'.json')) for run in runs}
stages=['base','pre100','post100','pre1000','post1000','pre10000','post10000','compact']
labels=['初始','1% 清理前','1% 清理后','10% 清理前','10% 清理后','100% 清理前','100% 清理后','压实后']
raw=[]
for run,doc in evidence.items():
    assert list(doc)==stages
    for label,x in doc.items():
        assert len(x['times'])==2 and all(len(q)==14 and min(q)>0 for q in x['times'])
        assert x['answers']==evidence['K1'][label]['answers'] and x['answers'][0]==20000
        assert x['size'][0:1]+x['size'][3:]==doc['base']['size'][0:1]+doc['base']['size'][3:]
        if run[0]=='L':
            assert not x['topology_rows']
        for i,q in enumerate(['topology','names']):
            for z,t in enumerate(x['times'][i]):
                plan=x['plans'][i]
                raw.append([run,label,q,z+1,z<3,t,x['answers'][i],plan['Vertex inline'],plan['Vertex heap']])
save('samples','run phase query round warm ns answer explain_vertex_inline explain_vertex_heap',raw)
def metric(k,phase,fn):
    return median(fn(v[phase]) for id,v in evidence.items() if id.startswith(k))
def qtime(k,phase,i):
    return metric(k,phase,lambda x:median(x['times'][i][3:])/1e6)
paired=[]
for label,phase in zip(labels,stages):
    u,v=[qtime(k,phase,0) for k in 'KL']
    w,x=[qtime(k,phase,1) for k in 'KL']
    inline,heap=[int(metric('L',phase,lambda v:v['plans'][1]['Vertex '+m])) for m in ('inline','heap')]
    paired.append([label,u,v,ratio(v,u),w,x,ratio(x,w),inline,heap])
save('paired','phase K_walk_ms L_walk_ms delta_walk K_name_ms L_name_ms delta_name L_inline L_heap',paired)
print('paired',paired[0],paired[5],paired[6])
def storage(k):
    return median(sum(doc['post10000']['size'][1:3])-sum(doc['base']['size'][1:3]) for run,doc in evidence.items() if run[0]==k)/1024
ks,ls=map(storage,'KL')
kw,lw=[metric(k,'pre10000',lambda x:x['mutation_ns']/1e6) for k in 'KL']
print('storage',ks,ls,'write',kw,lw)
for f in ['checksums',*['checksums-'+k for k in [*runs,'smoke','layers','mvcc','fault','snapshot','coverage','mixed','fields']]]:
    assert 'Bad checksums:  0' in (r/(f+'.txt')).read_text(),f
assert 'PASS SF1 after commit' in (r/'old.log').read_text()
pgxs=(r/'pgxs.log').read_text()
assert pgxs.count('Bad checksums:  0')==18
assert "'error': 1050" in pgxs and "'pass': 1042" in pgxs
assert all(f'PASS L{i} ' in pgxs for i in range(1,15))
assert 'PASS L15' in (r/'wide.log').read_text()
assert 'Bad checksums:  0' in (r/'checksums-wide.txt').read_text()
assert 'PASS L14' in (r/'mixed.log').read_text()
assert 'PASS L5' in (r/'snapshot.log').read_text()
assert 'PASS L11' in (r/'coverage.log').read_text()
assert 'PASS L8' in (r/'fields.log').read_text()
v=paired[6]
for f in ('checksums-visibility','k-checksums'):
    assert 'Bad checksums:  0' in (r/(f+'.txt')).read_text()
assert j['settings']==s['settings']
for prefix in ('','k-'):
    assert "Verified 31 source hashes" in (r/(prefix+'source.log')).read_text()
    assert "PASS 105 plans 1050 answers" in (r/(prefix+'bench.log')).read_text()
    assert len(json.load(gzip.open(r/(prefix+'plans.json.gz'))))==105
assert read(r/'storage.json')==read(r/'k-storage.json')
for group in ('snapshot','fields','coverage','mixed'):
    assert 'PASS L' in (r/(group+'.log')).read_text()
hv=values(hist,2)
historical=mean(median(hv[p]) for p in pairs)
print('historical K',historical)
agg=paired[5]
def worst(n,m):
    y=max(reads,key=lambda row:row[n]-row[m])
    return f'{y[0]}（{y[n]-y[m]:+.3f} ms）'
ms=sum(row[3]<row[2] for row in reads)
topology=['更新前','清理前','清理后']
summary=[]
for l,row in zip(topology,[paired[i] for i in (0,5,6)]):
    summary.append([l+' · 两跳计数',*row[1:4]])
    summary.append([l+' · 姓名长度求和',*row[4:7]])
summary.extend([['更新最后 9,000 点，ms',kw,lw,ratio(lw,kw)],['附加空间，KiB',int(ks),int(ls),ratio(ls,ks)]])
assert all(x['pre10000']['plans'][1]['Vertex heap']==agg[8] and x['post10000']['plans'][1]['Vertex inline']==v[7] for x in evidence.values())
md=f"""# pgadj 0.8-L　固定 NODE 与 Heap MVCC

方案 C 验证了两项设计目标。**每个 VID 只占一个固定 NODE 槽。点属性换根不再产生拓扑版本。** 在 10,000 个中间点全部改名并完成 VACUUM 后，两跳查询耗时由 {v[1]:.3f} 降至 {v[2]:.3f} ms，读取姓名的查询由 {v[4]:.3f} 降至 {v[5]:.3f} ms。旧根定位信息仍占用空间。

**静态 SF1 单独评估。** 同机新建实例，K 的 21 项等权均值 {a:.3f} ms，L 为 {b:.3f} ms（{ratio(b,a)}），{ms} 项更快。L 在所有 Person 改名后持旧快照重读原始数据为 {d:.3f} ms（相对干净 L 为 {ratio(d,b)}）。专项收益不能直接外推到全部查询。

## 1　属性变化时的数据路径

- 原始点和边保留在 PostgreSQL Heap。VID 按固定槽宽定位 NODE，C32 每槽 80 B，W64 每槽 104 B。8 KiB 页面分别容纳 100、77 个槽。
- 允许 HOT 时继续使用原 Heap 根。换根时在已有顶点绑定索引追加 24 B 记录，含 VID、前根 TID 和前序号。NODE 发布新的候选根，标记覆盖失效。失效期间全槽的属性副本都不参与返回值，邻接路由仍可用。
- 读属性时优先检查候选根。PostgreSQL 表访问方法根据快照选择可见行并核对 VID 和标签。新候选对读者不可见时回查旧根。单独修改属性不会触发邻接复制，纯拓扑路径无需追溯属性历史。
- VACUUM 的索引清理阶段检查活行、全可见位和当前槽身份，再用 Generic WAL 写回覆盖。存在旧快照或写锁冲突时可延迟。边与成员资格变化仍由 slot_history 和 Hash 索引管理路由版本。
- 新增顶点属性通过受管 DDL 注册可空列。text、integer、bigint 和 boolean 可用。原有行读取 NULL，写入后由 Heap 负责可见性和长值。新列不会自动挤占已有内联区。

## 2　修改后的遍历与读取

同机交错顺序为 L1、K1、K2、L2、K3、L3、L4、K4。每次新建数据库及 10,002 个顶点、30,000 条边。每阶段两条 Cypher 轮换执行，各预热 3 次、正式 11 次。每次独立运行先取中位数，再取同版本 4 次运行的中位数。变化为 L 相对 K 的时间或空间变化，负值代表减少。

{table('项目 K L 变化',summary)}

两跳计数有 20,000 条路径。姓名查询在一跳展开的 20,000 行上累计中间点 title 的长度，计时单位为 ms。两条查询的跳数和计算不同，不能相减估计单次回表成本。

~~~cypher
MATCH (s:Asset {{code:1}})-[:USES]->(t:Asset)-[:ROUTES]->(u:Asset)
RETURN count(*)

MATCH (s:Asset {{code:1}})-[:USES]->(t:Asset)
RETURN sum(size(t.title))
~~~

{table('累计改名 K两跳 L两跳 两跳变化 K姓名 L姓名 姓名变化 L内联 L回表',paired)}

三个写入批次分别更改 100、900、9,000 个不同顶点。每批之后先取样再执行 VACUUM，然后再次取样，最后额外测量显式压实。清理前后时间不含清理过程。最后一批写入的数值包含客户端调用和同步提交。

姓名查询在最后一批清理前的 L 计划记录 {agg[7]:,} 次内联与 {agg[8]:,} 次 Heap 访问，清理后为 {v[7]:,} 与 {v[8]:,} 次。计数来自独立 EXPLAIN，覆盖整条计划，可能包含起点及重复利用已取行。K 在这一阶段也恢复了内联，因此两版清理后的差异不能完全归因于少回表。关键路径变化是属性更新无需再逐点检查拓扑版本。

附加空间为顶点绑定索引主文件和 slot_history 含索引的总大小相对初始值之差，不计 Heap 行版本、WAL 或其他关系。三个 Store 在专项中均未扩展。K 新增 10,000 条拓扑记录，L 新增 0 条。L 的历史页需要显式压实才能回收磁盘空间。

## 3　SF1 静态 21 项查询

共 3,181,724 个顶点、17,256,038 条边。K 基线为 585d4be，L 使用本次实现。两个实例顺序运行，使用相同的 31 份已校验输入、Cypher、参数、辅助索引和固定乱序种子。测试环境为 PostgreSQL 18.7，CPU 0、1，shared_buffers 1 GiB，work_mem 32 MiB，fsync 开启，JIT 和并行查询关闭。Heap 与索引存放在磁盘文件中。测试只统计热读。

每项 5 组参数，预热 3 轮、正式 7 轮。取每组 7 次的中位数，再等权平均。计时从客户端调用预备语句到取完结果，不含 EXPLAIN 和摘要计算。每列各检查 105 个执行计划、1,050 次答案，与归档的 Neo4j 参考结果比对。本次未计时 Neo4j。这是 SF1 静态子集，未运行 LDBC 官方驱动的混合负载。

{table('查询 内容 K毫秒 L毫秒 L相对K L旧快照毫秒 旧相对干净L',reads)}

- 相对同机 K，L 延迟增加超过 5% 的查询共 {len(regressions)} 项。增加绝对时间最多的是 {worst(3,2)}。
- K 的历史均值为 {historical:.3f} ms。本轮重跑 K 相对历史为 {ratio(a,historical)}。SF1 每种状态仅一次连续实验，受主机波动和测试先后影响，不能把细小差异视作稳定收益。
- 旧快照实验在 REPEATABLE READ 建立后，由独立事务一次提交 9,892 个 Person 的 firstName 修改。0 次扫描旧邻接，0 条新增拓扑记录。三个原生 Store 大小不变，顶点绑定索引主文件达到 {vis["after"][0]//1024} KiB，另有 PostgreSQL 标签辅助索引增长 {label_delta:.0f} KiB。新旧事务各检查 9,892 个可见 TID，分别抽查三个姓名。旧快照完整重放 21 项，提交后改读新值。另一次 VACUUM 后抽查前 40 个 NODE 的失效标记均已清除。
- 旧快照相对干净 L 增加绝对时间最多的是 {worst(5,3)}。该对照同时包含旧快照、可见性变化、历史根查找和失效后的回表。新姓名会改变业务结果，因此没有拿新值视图去匹配原始答案。

## 4　哪些查询受整槽失效影响

105 个参数实例在新旧视图中的执行算子序列一致。以下为每个查询 5 组参数的独立 EXPLAIN 计数之和。内联按属性命中计数，回表按执行器获取顶点行计数，二者单位不同。时间仍按上一节的每查询口径计算。完整计数见 SF1 明细 CSV。

{table('查询 干净内联 干净回表 旧快照内联 旧快照回表 干净毫秒 旧快照毫秒 变化',ct)}

**只改 firstName，IC14 也受到影响。** 它需要路径上的 Person.id 和起终点标识，未读取姓名。整槽失效让原来可内联的 id 同时失去覆盖。5 组参数累计回表由 57 次增至 83,651 次，耗时增加 {reads[-1][5]-reads[-1][3]:.3f} ms。IS3 本身要返回姓名，延迟增加 {reads[2][5]-reads[2][3]:.3f} ms。两个查询相对增幅都很高，绝对代价相差很大。

下一步应优先验证按字段失效。先保留有不变性证明的业务 ID，姓名独立失效。必须同时验证删除、VID 复用、未提交修改与旧快照，避免复用其他实体的 ID。触及姓名的查询仍需 Heap 判断可见性。这个优化尚未计入本轮结果。

## 5　验收和限制

L1–L15 涵盖 C32、W64 跨页、350 次回滚、长事务、VACUUM、四种新增属性、12,800 字节长文本、置空、批量读取、VID 复用和删除重建。另回归 K 的读写、崩溃恢复及 J10/J11 测试。离线页校验未发现错误。沿用的 openCypher TCK 值比较中，1,042 例相符，1,050 例报错，另有 1,805 例未执行，结果与 K 一致。这些兼容性缺口尚未解决。测试脚本和接口见源码包 tests/l/README.md。

仅支持新建实验库，扩展安装版本仍为 0.8.0。写入接口要求管理员与 READ COMMITTED，同图写事务仍排队。Cypher 前端为只读子集。字段扩展需要独占锁，尚未实现无模式 SET。拓扑更新仍可能重排端点，历史定位页暂不在线回收。长期高频更新、恢复开销和复制仍需单独验证。
"""
(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与样本'),('.md','Markdown'),('-paired.csv','专项对照'),('-reads.csv','SF1 明细'),('-samples.csv','原始样本')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-L ｜ 固定 NODE 与 Heap MVCC</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　方案 C</header><nav>{nav}</nav>{body}</main></html>')
