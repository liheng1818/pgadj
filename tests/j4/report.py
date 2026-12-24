"""Verify raw SF1 evidence and regenerate the J4 reader tables without a server."""
from pathlib import Path
from statistics import mean, median
import csv, json, html, gzip, hashlib, sys, random

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name="pgadj-J4"
def load(s):
    return json.loads(Path(s+".json").read_text())
def hashed(val):
    return hashlib.sha256(json.dumps(val,sort_keys=True,separators=(",",":"),ensure_ascii=False).encode()).hexdigest()
def shape(n):
    return [n.get(k) for k in ("Node Type","Custom Plan Provider","Relation Name","Index Name",
            "Function Name","Join Type","Strategy")] + [[shape(z) for z in n.get("Plans",[])]]
def writecsv(key,rows):
    with (out/(name+"-"+key+".csv")).open("w",encoding="utf-8-sig",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
def pct(a,b):
    return 100*(b/a-1)
def delta(a,b):
    return f"{pct(a,b):+.2f}%"

qs=[k+str(i+1) for k,n in [('IC',14),('IS',7),('G',12)] for i in range(n)]
cases=load("../i/cases")
ref=load("../i/neo-answers")
base=load("../j/results/plans")
tests=load("results/acceptance")
sf=load("results/paired")
build=load("results/prepare")
with gzip.open("results/paired-plans.json.gz","rt") as f:
    plans=json.load(f)
keys=[(k,i) for k in qs for i in range(5)]
assert set(map(tuple,tests["compilers"]))==set(keys)
assert len(plans)==len(keys)==165
assert all("Bad checksums:  0" in p.read_text() for p in Path("results").glob("checksums*.txt"))
assert "Bad checksums:  0" in Path("results/checksums.txt").read_text()
assert sf["warm"]==3 and sf["formal"]==7 and sf["uncached"]==3 and len(sf["rounds"])==13
assert build["warm"]==2 and len(build["rounds"])==9
assert load("results/storage")==load("../j/results/storage")
for k,i in keys:
    t=f"{k}-{i}"
    old,new=plans[t]
    assert new["binder"]=="age-pgadj-c" and "binder" not in old
    assert old["parsed_now"]==new["bound_now"]==(i==0)
    assert all(old[x]==new[x]==base[t][x] for x in ("sql","columns","parameters","operators"))
    assert shape(old["physical"]["Plan"])==shape(new["physical"]["Plan"])
    assert new["bound"]["events"][-1]["columns"]==new["columns"]
    assert new["bound"]["revision"]==new["revision"]
for series in (sf,build):
    for j,r in enumerate(series["rounds"]):
        assert len(r)==165 and {(x[0],x[1]) for x in r}==set(keys)
        for k,i,first,a,b,*rest in r:
            assert min(a,b)>0 and first==(5*list(cases).index(k)+i+j)%2
            if series is sf:
                assert rest==[hashed(ref[f"{k}-{i}"])]
hot=sf["rounds"][3:10]
miss=sf["rounds"][10:]
prep=build["rounds"][2:]
rows=[]
queries=[]
for k,i in keys:
    item=dict(query=k,case=i,parameter_source=json.dumps(cases[k][i],ensure_ascii=False),
              reference_sha256=hashed(ref[f"{k}-{i}"]))
    for label,rounds,scale in (("hot_ms",hot,1e6),("miss_ms",miss,1e6),("prepare_us",prep,1e3)):
        data=[x for r in rounds for x in r if x[:2]==[k,i]]
        for idx,side in enumerate(("J","J4")):
            a=[x[idx+3]/scale for x in data]
            item[side+"_"+label]=median(a)
            item[side+"_"+label+"_raw"]=json.dumps(a)
        item[label+"_change_pct"]=pct(item["J_"+label],item["J4_"+label])
    rows.append(item)
writecsv("inputs",rows)

def summarize(group,label):
    v=dict(query=label)
    for mode in ("hot_ms","miss_ms","prepare_us"):
        a,b=[mean(x[s+"_"+mode] for x in rows if x["query"] in group) for s in ("J","J4")]
        v["J_"+mode],v["J4_"+mode],v[mode+"_change_pct"]=a,b,pct(a,b)
    return v

queries=[summarize([k],k) for k in qs]
writecsv("summary",queries)
allq=summarize(qs,"全部")
groups=[summarize([q for q in qs if q.startswith(s)],s) for s in ("IC","IS","G")]+[allq]
def printrow(x):
    return " | ".join([x["query"]]+[f"{x[k]:.3f}" if k.endswith("ms") else f"{x[k]:.1f}" if k.endswith("us") else f"{x[k]:+.2f}%" for k in list(x)[1:]])
round_diffs=[pct(sum(x[3] for x in r),sum(x[4] for x in r)) for r in hot]
signs=[sum(x["hot_ms_change_pct"]<cut for x in queries) for cut in [-5,0,5.0000001]]
lo,hi=sorted(queries,key=lambda z:z["hot_ms_change_pct"])[::32]
print("faster, within 5%, slow",signs[0],signs[2]-signs[0],33-signs[2],"rounds",round_diffs)
for r in groups+queries:
    print(printrow(r))

repeat=load("results/recheck")
assert len(repeat["rounds"])==36 and repeat["warm"]==4 and repeat["formal"]==32
flagged=[q["query"] for q in queries if abs(q["hot_ms_change_pct"])>5]
rkeys=[(k,i) for k in flagged for i in range(5)]
for r in repeat["rounds"]:
    assert len(r)==len(rkeys) and {(x[0],x[1]) for x in r}==set(rkeys)
    for k,i,first,a,b,h in r:
        assert min(a,b)>0 and h==hashed(ref[f"{k}-{i}"])
retest=[]
for k in flagged:
    nums=[]
    for i in range(5):
        samples=[x for r in repeat["rounds"][4:] for x in r if x[:2]==[k,i]]
        assert len(samples)==32 and sum(x[2] for x in samples)==16
        nums.append([median(x[t] for x in samples)/1e6 for t in (3,4)])
    a,b=map(mean,zip(*nums))
    q=next(x for x in queries if x["query"]==k)
    retest.append(f'| {k} | {q["hot_ms_change_pct"]:+.2f}% | {a:.4f} | {b:.4f} | {delta(a,b)} |')
# Resample seven complete, paired rounds as blocks, preserving all inputs.
# The resulting percentiles describe run-to-run sensitivity on this machine.
def sensitivity():
    rng=random.Random(4382)
    block=[[(x[3],x[4]) for x in sorted(r)] for r in hot]
    samples=[]
    for _ in range(1500):
        picked=rng.choices(block,k=7)
        old=new=0
        for col in zip(*picked):
            a,b=zip(*col)
            old+=median(a)
            new+=median(b)
        samples.append(pct(old,new))
    samples.sort()
    return samples[37],samples[-38]
low,high=sensitivity()
gate=load("results/gate")
assert not gate["-1"] and all(gate[str(i)][0]["Custom Plan Provider"]=="PgAdjDistinct" for i in range(4))
assert tests["stages"].keys()==set("ABCDE")
lines=[]
def line(s=""):
    lines.append(s)
def table(entries):
    line("| 范围 | J 热测 ms | J4 热测 ms | 热测变化 | J 首次 ms | J4 首次 ms | 首次变化 | J 准备 µs | J4 准备 µs | 准备变化 |")
    line("|:---|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for r in entries:
        line("| "+printrow(r)+" |")
    line()
a,b=allq["J_hot_ms"],allq["J4_hot_ms"]
m,n=allq["J_miss_ms"],allq["J4_miss_ms"]
u,v=allq["J_prepare_us"],allq["J4_prepare_us"]
line("# pgadj 0.8-J4 · AGE 语义绑定与 SF1 静态热测")
line()
line(f"**165 组输入全部通过，未见稳定的热测提速。** 复用计划时，J 与 J4 的端到端时延分别为 {a:.3f} 和 {b:.3f} ms，变化 {delta(a,b)}。首次准备可执行计划增加 {v-u:.1f} µs，33 项均有增加。短查询首次使用时更容易感受到这项成本。")
line()
line("## 主要结论")
line()
line(f"- **语义与计划**　对 14 项 IC、7 项 IS、12 项图遍历专项分别使用 5 组参数。每一侧的 2,145 次执行都通过规范化结果摘要校验。165 对 SQL、列名、参数、算子描述和 PostgreSQL 计划结构一致。")
line(f"- **热测**　{signs[2]-signs[0]} 项的变化在 ±5% 以内。7 轮总耗时变化从 {min(round_diffs):+.2f}% 到 {max(round_diffs):+.2f}%。对 7 个完整配对轮次有放回重采样 1,500 次，主指标变化的第 2.5 至 97.5 百分位为 {low:+.2f}% 到 {high:+.2f}%。轮次有限，此范围用于观察波动，不作等效性证明。")
line(f"- **首次执行**　保持数据页预热，强制两版计划缓存未命中，端到端时延从 {m:.3f} 变为 {n:.3f} ms（{delta(m,n)}）。{sum(x['miss_ms_change_pct']>0 for x in queries)} 项上升。分阶段计时中，准备耗时从 {u:.1f} 增至 {v:.1f} µs（{delta(u,v)}）。")
line("- **建议**　保留 C 绑定器的作用域、实体和属性校验。下一步分别计时目录读取、C 语义遍历、JSON 编解码、Python 规则与 SPI 准备。把诊断事件改为按需生成，普通执行仅传递必要的绑定信息，再用同一组用例验证。当前数据不足以把开销全部归于某一个环节。")
line()
line("## 分组表现")
line()
line("下表及逐项表按参数组取中位数，再对查询和输入等权求均值。变化为 J4 相对 J 的时延变化，正值表示较慢。首次执行和热测是独立轮次，不能直接相减来估算 Binder 成本。")
line()
table(groups)
line("## 超过 5% 的查询复测")
line()
line("采用相同后端配置和输入，在独立连接中仅执行下列三项。每组预热 4 轮后计时 32 轮，双方各先执行 16 次。复测单独报告，保留原来的 33 项主测。")
line()
line("| 查询 | 主测变化 | J 复测 ms | J4 复测 ms | 复测变化 |")
line("|:---|---:|---:|---:|---:|")
lines.extend(retest)
line()
line("这三项在独立复测中均回到 ±2.5% 以内。主测中的变化没有稳定重现，独立复测无法排除混合负载下的缓存干扰。")
line()
line("## 33 项逐条结果")
line()
table(queries)
line("## 实现与验收")
line()
line("以 575b70a 为旧基线。两个版本共用 AGE 派生 C 解析器、同一套 PostgreSQL heap、原生 NODE、Relationship XD、Dense 索引和冻结图统计。J 使用原有 Python 语义规则。J4 移植 Apache AGE 2c8be68 的解析状态、实体登记及跨作用域查找，沿用逐项标识聚合的思路，以 pgadj 的目录和变量槽位适配原生索引。")
line()
line("| 阶段 | 新增验收 | 核对内容 |")
line("|:---|---:|:---|")
for (stage,test),desc in zip(tests["stages"].items(),[
    "关联引用、WITH 隔离、子作用域、重复别名",
    "OPTIONAL MATCH 可空性、点边类型、UNWIND",
    "标签和类型 ID、点边属性、heap 列号与类型",
    "聚合分组、错误作用域、函数参数和表达式类型",
    "路径范围、原生算子、缓存命中和重新绑定"]):
    line(f"| J4-{stage} | {len(test)} | {desc} |")
line("| J4-F | 165 对 | 归档计划、新旧计划、逐输入规范结果、缓存与端到端计时 |")
line()
line("通用规划器消费已绑定的列、标签、可选关系集合与分组位置，SNB 规则读取已绑定的关系列表、物理属性列与输出列。pgadj.cypher_bound 可查看树和绑定事件，pgadj.cypher_plan 提供 binder、bound_now、cache_hit 和执行计划。内联候选标识仅描述布局能力。生成 SQL 仍使用 PL/Python 和 SPI，并保留 SNB 专用改写。该阶段未实现完整 openCypher、通用 C 图执行计划或动态写入。")
line()
line("## 如何解读数据")
line()
line("- **数据与资源**　PostgreSQL 18.7，2 个逻辑 CPU 配额、8 GiB 内存，shared_buffers 1 GiB，work_mem 32 MiB，JIT 和并行查询关闭。磁盘上的 3,181,724 个点和 17,256,038 条边来自 31 个已核验的 SF1 文件。装载期允许临时排序使用共享内存，测试连接使用默认磁盘临时空间。停库校验未发现损坏页面。")
line("- **对照**　把旧版代码注册为会话临时函数，与新版共用连接和同一份 J4 图注册记录。旧代码读取其中的统计量并沿用旧映射。两个函数分开缓存编译结果，未缓存查询结果。每轮随机排列输入，同一输入相邻执行，交替先后。每侧预热 495 次、正式执行 1,155 次、首次执行 495 次。")
line("- **端到端**　从客户端发起带参数的查询开始，计入服务端查询、结果传输、解码和收完全部结果，随后才规范化和校验。首次执行使用唯一注释绕开两侧的计划缓存，保持数据页预热。热测的 7 轮与首次的 3 轮分别汇总。")
line("- **准备阶段**　测试专用函数只清理计划缓存，预热 2 轮后计时 7 轮。从调用 dispatch 到获得未迭代的结果生成器，包括图元数据、解析、绑定、规则改写、SPI prepare 和运行前提示。它不含结果迭代与客户端往返，也不代表纯 C Binder 的独立耗时。")
line("- **语义范围**　采用仓库内静态查询及既有规范化规则，处理无序集合、并列结果、IS4 列序和 IC13 不连通表示。复用保存的 Neo4j Block 答案，只核对结果，本轮没有重新计时 Neo4j。33 项包含 21 条 SNB 读取和 12 条专项，不含更新、并发吞吐或官方认证。样本通过不能推导全部 Cypher 的等价性。")
line()
md="\n".join(lines)
(out/(name+".md")).write_text(md)
print("sensitivity",low,high)


import re,subprocess
esc=html.escape
body=subprocess.run(["pandoc","-f","gfm","-t","html","--wrap=none"],input=md,text=True,
                   capture_output=True,check=True).stdout
body=re.sub(r"<colgroup>.*?</colgroup>","",body,flags=re.S)
body=body.replace("<table>",'<div class="grid"><table>').replace("</table>","</table></div>")
body=body.replace("<h1",'<div class="eyebrow">PGADJ &nbsp; / &nbsp; PERFORMANCE LAB &nbsp; • &nbsp; 0.8-J4</div><h1',1)
cards='<section class="metrics">'
for label,num,extra in [("语义与计划","165 / 165","每项 5 组参数"),
                      ("计划命中",delta(a,b),f"{a:.3f} → {b:.3f} ms"),
                      ("首次执行",delta(m,n),f"{m:.3f} → {n:.3f} ms"),
                      ("服务端准备",delta(u,v),f"{u:.1f} → {v:.1f} µs")]:
    cards+=f'<div>{label}<b>{num}</b><small>{extra}</small></div>'
body=body.replace("</h1>","</h1>"+cards+"</section>")
details=['<h2 id="queries">查询与绑定明细</h2><p>展开查看原始 Cypher、5 组参数的热测中位数和第一组输入对应的绑定结果。参数文件与实际调用的转换规则见 tests/i/check.py。</p>']
for k in qs:
    plan=plans[k+"-0"][1]
    text=Path("../h/queries/"+k+".cypher").read_text().strip()
    one=next(x for x in queries if x["query"]==k)
    dd=one["hot_ms_change_pct"]
    details.append(f'<details id="d-{k}"><summary>{k} <span>{one["J_hot_ms"]:.3f} → {one["J4_hot_ms"]:.3f} ms　{dd:+.2f}%</span></summary>')
    details.append('<pre>'+esc(text)+'</pre><div class="grid"><table><thead><tr><th>输入</th><th>J ms</th><th>J4 ms</th><th>变化</th><th>参数文件原值</th></tr></thead><tbody>')
    for x in rows:
        if x["query"]==k:
            details.append(f'<tr><td>{x["case"]}</td><td>{x["J_hot_ms"]:.3f}</td><td>{x["J4_hot_ms"]:.3f}</td><td>{x["hot_ms_change_pct"]:+.2f}%</td><td><code>{esc(x["parameter_source"])}</code></td></tr>')
    details.append('</tbody></table></div>')
    for title,field in (("绑定事件","bound"),("算子与改写","operators"),("生成的 SQL","sql")):
        datum=plan[field]
        if not isinstance(datum,str):
            datum=json.dumps(datum,ensure_ascii=False,indent=2)
        details.append('<details><summary>'+title+'</summary><pre>'+esc(datum)+'</pre></details>')
    details.append("</details>")
    body=re.sub(r'(<td[^>]*>)'+k+r'</td>',r'\1<a href="#d-'+k+'">'+k+'</a></td>',body)
body+="".join(details)
nav=''.join(f'<a href="{name}{suffix}">{label}</a>' for label,suffix in [
    ("逐项 CSV","-summary.csv"),("参数明细 CSV","-inputs.csv"),("Markdown",".md"),("源码和证据包",".zip")])
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj 0.8-J4　|　SF1 新旧 Binder 对照</title>
<style>
*{box-sizing:border-box}html{background:#f7f9fb;color:#182f41;font:16px/1.75 system-ui,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}body{margin:0}main{max-width:1160px;margin:auto;padding:0 36px 64px}
nav{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:20px 0 37px}a{color:#006961;text-underline-offset:3px}nav a{background:#e4f1f0;border-radius:6px;padding:6px 12px;text-decoration:none;font-size:14px;font-weight:560}nav a:last-child{background:#174464;color:white}nav a:hover{box-shadow:0 0 0 2px #087d72}
.eyebrow{color:#0b7361;font:bold 13px/1.3 ui-monospace,monospace;letter-spacing:.12em}h1{font-size:clamp(25px,3.6vw,40px);line-height:1.33;letter-spacing:-.03em;margin:14px 0 25px}h2{margin:40px 0 12px;font-size:23px}p,li{max-width:92ch}ul{padding-left:21px}li{margin-bottom:12px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:26px}.metrics div{border:1px solid #d5e2e6;border-top:3px solid #347495;background:white;padding:16px 20px;border-radius:8px;color:#445d70;font-size:14px}.metrics div:first-child{border-top-color:#008775}.metrics div:last-child{border-top-color:#c07122}.metrics b{font-size:clamp(21px,2.6vw,32px);display:block;color:#102f49}.metrics small{font-size:14px}
.grid{border:1px solid #d4e0e5;border-radius:9px;overflow-x:auto;background:white;margin:16px 0}table{width:100%;font-size:14px;border-collapse:collapse}td,th{padding:10px 12px;text-align:right;white-space:nowrap}td:first-child,th:first-child{position:sticky;left:0;text-align:left;font-weight:650;background:inherit}th{background:#19394d!important;color:white;font-size:13px}tr{background:white}tr:nth-child(even){background:#f2f7fa}tr:hover{background:#e0f1f0}td:nth-child(4){font-weight:600}details{border:1px solid #d7e2e8;border-radius:7px;background:white;padding:9px 15px;margin:7px 0;scroll-margin:15px}summary{font-weight:650;cursor:pointer}summary span{float:right;font:14px/2 ui-monospace,monospace;color:#246470}pre{background:#112e40;color:#e5f4f7;font:13px/1.6 ui-monospace,monospace;white-space:pre-wrap;overflow-wrap:anywhere;padding:18px;border-radius:6px;max-height:480px;overflow:auto}details:target{border-color:#118a7d}
@media(max-width:750px){main{padding:0 14px 36px}.metrics{grid-template-columns:repeat(2,1fr);gap:8px}.metrics div{padding:10px}.metrics small{font-size:12px}nav{padding-bottom:23px}nav a{font-size:13px;padding:4px 7px}summary span{font-size:12px}td,th{padding:10px 8px}}
@media print{body{background:white}nav,details{display:none}main{padding:0}.grid{overflow:visible}td,th{padding:5px;font-size:10px}tr,section{break-inside:avoid}}
</style><main><nav>"""+nav+'<a href="#queries">查询明细 ↓</a></nav>'+body+"""</main>
<script>function detail(){const d=document.getElementById(location.hash.slice(1));if(d&&d.tagName==='DETAILS')d.open=true}window.addEventListener('hashchange',detail);detail()</script></html>"""
assert page.count('<a href="#d-')==33+len(flagged) and page.count('<details id="d-')==33
(out/(name+".html")).write_text(page)
