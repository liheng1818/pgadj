"""Check raw evidence and build a portable report from the supplied files."""
import csv,gzip,json,hashlib,sys,subprocess,re
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import median,mean

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name='pgadj-L2'
r=Path('results')
def read(path):return json.loads(Path(path).read_text())
l=Path('../l/results')
s=read(r/'bench.json')
j=read(l/'bench.json')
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
samples=[]
runs={}
def data(name,directory,phase):
    docs=read(directory/('aug.json' if phase=='old' else 'bench.json'))
    pp=json.load(gzip.open(directory/('aug-plans.json.gz' if phase=='old' else 'plans.json.gz')))
    assert docs['query_sha256']==s['query_sha256']
    assert all(x==docs['settings'][k] for k,x in s['settings'].items() if k!='label_index_bytes')
    assert (docs['warm'],docs['formal'],len(docs['rounds']))==(3,7,10)
    assert len(pp)==105
    vals=defaultdict(list)
    for z,round_ in enumerate(docs['rounds']):
        assert len(round_)==105 and {(x[0],x[1]) for x in round_}==set(pairs)
        for k,i,ns,h,count in round_:
            plan=pp[f'{k}-{i}']['Plan']
            assert count==plan['Actual Rows']==plan['Results']
            assert plan['Custom Plan Provider']=='GraphExpandPipeline' and not plan.get('Plans')
            assert plan['Vertex heap scans']==0 and ns>0 and ans[k,i]==h
            if z>=3: vals[k,i].append(ns/1e6)
            samples.append([name,phase,k,i,z+1,z<3,ns,h])
    return {k:[mean(median(vals[k,i]) for i in range(5)),
               *[sum(pp[f'{k}-{i}']['Plan']['Vertex '+m] for i in range(5)) for m in ('inline','heap')]]
               for k in keys}
for version,root in [('L',l),('L2',r)]:
    for phase in ('base','old'):
        runs[version,phase]=data(version,root,phase)
    assert '31 source hashes' in (root/'source.log').read_text()
assert read(l/'storage.json')==read(r/'storage.json')
assert read(l/'visibility.json')==read(r/'visibility.json')
assert read(r/'visibility.json')['stats']==dict(changed=9892,owners=9892,hot=0,scanned_arcs=0)
u,v,w,x=runs.values()
show=[]
metrics=[]
for k,t in zip(keys,titles):
    a,b,c,d=[group[k][0] for group in (u,w,v,x)]
    row=[k,t,a,b,ratio(b,a),c,d,ratio(d,c),ratio(d,b)]
    show.append(row)
    metrics.append(row+u[k][1:]+w[k][1:]+v[k][1:]+x[k][1:])
save('reads','query title L_base L2_base change_base L_old L2_old change_old L2_old_vs_base L_inline L_heap L2_inline L2_heap L_old_inline L_old_heap L2_old_inline L2_old_heap',metrics)
base1,base2,old1,old2=[mean(row[n] for row in show) for n in (2,3,5,6)]
print('mean base and old',base1,base2,old1,old2)
print('IC14',metrics[-1])
print('IS3',metrics[2])
focused=[]
for phase,label in [('old','旧快照'),('new','新快照'),('vacuum','清理后')]:
    obj=read(r/f'focus-{phase}.json')
    assert obj['phase']==phase and len(obj['rounds'])==10
    vals=defaultdict(list)
    for z,round_ in enumerate(obj['rounds']):
        assert len(round_)==10 and {(k,i) for k,i,*_ in round_}=={(k,i) for k in ['IC14','IS3'] for i in range(5)}
        for k,i,ns,h in round_:
            expected=ref[f'{k}-{i}']
            if k=='IS3' and phase!='old':
                expected=[[rec[0],'Lchanged',*rec[2:]] for rec in expected]
            assert ns>0 and h==digest(expected)
            if z>=3:vals[k,i].append(ns/1e6)
            samples.append(['L2','focus-'+phase,k,i,z+1,z<3,ns,h])
    for k in ('IC14','IS3'):
        row=[k,label,mean(median(vals[k,i]) for i in range(5))]
        row.extend(sum(obj['plans'][f'{k}-{i}']['Vertex '+m] for i in range(5)) for m in ('inline','heap'))
        focused.append(row)
print('focus',focused)
assert len(samples)==4500
save('focus','query snapshot ms inline heap',focused)
save('samples','version phase query parameter round warmup ns answer_sha256',samples)
assert x['IC14'][2]<v['IC14'][2]*.05
for phase in (0,2):
    assert focused[phase][4]<v['IC14'][2]*.05
pgxs=(r/'pgxs.log').read_text()
assert pgxs.count('Bad checksums:  0')==22
assert 'Bad checksums:  0' in (r/'checksums.txt').read_text()
assert "'error': 1050" in pgxs and "'pass': 1042" in pgxs
assert all(f'PASS L{i} ' in pgxs for i in range(1,16))
assert all(f'PASS F{i} ' in pgxs for i in range(1,9))
assert 'PASS SF1 after commit' in (r/'old.log').read_text()
def over(limit,col,base):
    return '、'.join(f'{row[0]} {ratio(row[col],row[base])}' for row in show if row[col]>row[base]*limit) or '无'

compare=[]
control={}
for n in ['L-a','L2-a','L2-b','L-b']:
    d=read(r/(n+'.json'))
    assert d['name']==n and d['answers']==[sum(range(2,10002))*2,2*sum(len('asset'+str(i)) for i in range(2,10002))]
    assert 'Bad checksums:  0' in (r/('checksums-'+n+'.txt')).read_text()
    assert all(len(t)==14 and min(t)>0 for t in d['times'])
    control[n]=d
    compare.append([n,*[median(t[3:])/1e6 for t in d['times']],*[k for row in d['plans'] for k in row]])
for ver in ('L','L2'):
    assert control[ver+'-a']['plans']==control[ver+'-b']['plans']
assert control['L-a']['plans'][0][1]==10001 and control['L2-a']['plans'][0]==[20000,1]
assert control['L-a']['plans'][1]==control['L2-a']['plans'][1]==[0,10001]
time_id,time_name=[ratio(mean(row[i] for row in compare[1:3]),mean(row[i] for row in compare[::3])) for i in (1,2)]
print('projection control',compare,time_id,time_name)
def count_heap(group):
    return sum(row[2] for row in group.values())
original=count_heap(v)-count_heap(u)
remaining=count_heap(x)-count_heap(w)
assert w['IC14'][1]==x['IC14'][1] and all(row[3]==w['IC14'][1] for row in focused[::2])
core=[]
for k in ('IC14','IS3'):
    for lab,g in [('L 基准',u),('L 旧快照',v),('L2 基准',w),('L2 旧快照',x)]:
        core.append([k,lab,*g[k]])
md=f"""# pgadj 0.8-L2　NODE 属性按字段失效

## 1　改名对只读 ID 查询的影响

9,892 个 Person 改名后，旧快照仍要读原始数据。**IC14 的顶点回表由 L 的 {v['IC14'][2]:,} 次降至 L2 的 {x['IC14'][2]:,} 次**。相应的平均延迟从 {v['IC14'][0]:.3f} ms 变为 {x['IC14'][0]:.3f} ms（{ratio(x['IC14'][0],v['IC14'][0])}）。相比同版干净数据，IC14 耗时变化 {ratio(x['IC14'][0],w['IC14'][0])}。

{table('查询 版本与快照 耗时ms 内联命中 顶点回表',core)}

IC14 遍历所有最短路径并读取路径顶点和关系端点的业务 ID。只改 firstName 时，ID 字段仍有效。IS3 同时返回姓名、ID 和好友关系创建时间。修改过的名字必须经过 Heap，所以 IS3 仍有回表。计数为五组参数独立 EXPLAIN ANALYZE 的总和，内联按属性访问计数，回表按执行器获取顶点行计数，不代表物理磁盘读次数。

L2 干净数据和旧快照的 IC14 内联命中数相同。清理前多出的 20 次取行分布在五组参数中的三组，增量依次为 2、0、16、0、2。VACUUM 后回到 57 次。代码仍可能在 VM 不能证明整页可见时为未修改槽拉取 Heap 行。现有计数未逐行标记原因，无法把这 20 次访问全部归因于某一分支。

### 相同邻接上只改变投影字段

额外使用 10,002 个顶点、30,000 条边的受控图。保留旧快照，将 10,000 个中间顶点的 title 改为同一新值，随后通过同一条一跳路径读 20,000 行。两条语句分别计算 sum(t.code) 和 sum(size(t.title))。每组独立建库，按下表顺序交错测试，每次预热 3 轮，取 11 次正式调用的中位数。这里属于独立专项，未混入 SF1。

{table('运行 ID毫秒 姓名毫秒 ID内联 ID回表 姓名内联 姓名回表',compare)}

同一投影在两个实例上取均值，L2 读取 ID 的延迟相对 L 为 {time_id}，读取姓名为 {time_name}。专项只对比相同投影的两个版本。两条语句都校验旧快照下的聚合值。

## 2　新旧事务和清理后的复核

在同一次更新中先保留 REPEATABLE READ 旧视图，再提交读事务获取新快照，最后执行 VACUUM。每个状态额外执行 100 次查询并校验结果。IC14 沿用原始答案，IS3 的新视图只替换对应 firstName，保留原顺序并逐行比较。这里的专项与全套查询使用不同执行顺序。

{table('查询 L2状态 耗时ms 内联命中 顶点回表',focused)}

两份视图各有 9,892 个 TID 与当时可见的 Heap 行一致。更新过程未扫描旧邻接，拓扑版本新增 0 条。清理后抽查前 40 个 Person，脏标记都已清除。

## 3　完整 SF1 静态 21 项

|场景|L 平均 ms|L2 平均 ms|耗时变化|
|---|---:|---:|---:|
|无更新|{base1:.3f}|{base2:.3f}|{ratio(base2,base1)}|
|改名后旧快照|{old1:.3f}|{old2:.3f}|{ratio(old2,old1)}|

对 105 个计划的计数求和，L 版改名后新增 {original:,} 次顶点回表，L2 新增 {remaining:,} 次，额外回表减少 {(1-remaining/original)*100:.1f}%。L 版旧快照相对自身基准变化 {ratio(old1,base1)}，L2 为 {ratio(old2,base2)}。原始数据和旧快照各完成 105 个计划检查和 1,050 次结果比对。最后一列只比较 L2 两种状态。

{table('查询 内容 L基准 L2基准 基准变化 L旧 L2旧 旧视图变化 L2旧对基准',show)}

相较 L，干净数据上延迟增加超过 5% 的项目为 {over(1.05,3,2)}。旧快照上增加超过 5% 的项目为 {over(1.05,6,5)}。本次复用同机的 L 版归档，各状态一次完整运行，存在主机负载、运行顺序与缓存扰动。回表计数可以直接验证失效粒度，较小的延迟差异不宜解释为稳定的性能变化。

## 4　实现与适用范围

L2 继续使用固定 NODE、Relationship XD、Dense 三个图 Store 和 PostgreSQL Heap MVCC，没有增加 Node XD。C32 和 W64 每槽仍为 80 B、104 B。三个 Store 实测大小与 L 一致。顶点绑定索引保留每条 24 B 的旧根信息。

顶点换根时，在候选 TID 偏移的空闲位分别标识标量、附加整数、第一和第二个文本字段能否继续使用。连续写入只会缩小保留集合。受管 vset 依据物理列号决定失效范围，写入生成列的依赖字段时保守关闭生成列覆盖。插入和 VID 复用全部清空。直接修改业务 ID 仍会让该字段失效。真正过期的字段回到 Heap，VACUUM 取得可靠可见性证明后恢复完整内联。

换根期间，原标量字的低 41 位保存旧根位置，高 23 位可保留小标量。超出 −4,194,304 至 4,194,303 的非空标量临时回表。附加整数 ID 仍是 64 位。这一轮没有扩大两个文本共用的 32 字节空间。批量行投影如有字段未覆盖，整行取自 Heap。

## 5　方法与验收边界

- PostgreSQL 18.7，CPU 0 和 1，shared_buffers 1 GiB，work_mem 32 MiB，fsync 开启，JIT 与并行查询关闭。磁盘 Heap 和图索引，热读。3,181,724 个顶点、17,256,038 条边，31 份输入通过校验。
- 每个模板 5 组参数，打乱顺序，预热 3 轮、正式 7 轮。每组取中位数，模板和套件均等权平均。单位为毫秒，统计客户端调用预备语句至取完结果。计划采集与答案校验不计时。
- L 基线为 dbe36fe 的归档。沿用 Neo4j 参考答案，未重计 Neo4j 延迟。此次执行 SF1 静态查询及事务专项，未执行 LDBC 官方混合负载。新值视图仅复核 IC14 和 IS3。
- 新增 F1–F8 和相同邻接投影对照，复跑 L1–L15、K 读写和故障恢复、J10/J11 回归。PGXS 重新编译后进行离线页校验。openCypher TCK 的原有值比较中 1,042 例相符、1,050 例报错，另有 1,805 例未执行。
- 当前限新建实验库。受管写入要求管理员和 READ COMMITTED，同图写事务仍串行。无原地迁移、完整 Cypher 写语法或历史页在线回收。详细协议、测试和复现步骤见源码包 tests/l2/README.md。
"""
(out/(name+'.md')).write_text(md)
body=subprocess.run(['pandoc','-f','gfm','-t','html5','--wrap=none'],input=md,text=True,capture_output=True,check=True).stdout
body=body.replace('<table','<div class="scroll"><table').replace('</table>','</table></div>')
css="""*{box-sizing:border-box}body{font:16px/1.8 system-ui,sans-serif;background:#f3f5f8;color:#182c40;margin:0}main{max-width:1140px;margin:auto;background:white;padding:clamp(16px,4vw,56px)}h1,h2{line-height:1.4;letter-spacing:-.02em}h1{font-size:clamp(24px,4vw,39px)}h2{margin-top:46px;border-top:2px solid #0d655f;padding-top:24px}p{max-width:95ch}code{overflow-wrap:anywhere}.scroll{overflow:auto;max-height:75vh}table{border-collapse:separate;border-spacing:0;width:100%;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}th,td{padding:9px 10px;text-align:right;border-bottom:1px solid #e0e6ec}th{background:#15364e;color:white;position:sticky;top:0}td:first-child,th:first-child{text-align:left;font-weight:600}tbody tr:nth-child(even){background:#f0f5f6}tbody tr:hover{background:#dff3ec}a{color:#075c59;margin-right:18px;display:inline-block}header{color:#09655d;font-size:13px;letter-spacing:.13em;font-weight:700}nav{margin:10px auto 22px} @media print{body,main{background:white;padding:0}nav{display:none}.scroll{max-height:none;overflow:visible}table{font-size:10px}td,th{padding:4px}th{color:black;position:static}tr{break-inside:avoid}}"""
links=[('.zip','源码与样本'),('.md','Markdown'),('-focus.csv','专项对照'),('-reads.csv','SF1 明细'),('-samples.csv','原始样本')]
nav=''.join(f'<a href="./{name}{u}" download>{v}</a>' for u,v in links)
(out/(name+'.html')).write_text(f'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj 0.8-L2 ｜ 内联属性按字段失效</title><style>{css}</style><main><header>POSTGRESQL 18　/　PGADJ　/　方案 C · L2</header><nav>{nav}</nav>{body}</main></html>')
