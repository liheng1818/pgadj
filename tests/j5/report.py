"""Recheck the three independently loaded SF1 point-query runs and render the report."""
from collections import defaultdict
from csv import DictWriter
from html import escape
from pathlib import Path
from statistics import mean,median
import json
import subprocess
import sys

assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
base="pgadj-J5"
src=Path("results")
def read(p):
    return json.loads(p.read_text())
def tree(n):
    yield n
    for child in n.get("Plans",[]):
        yield from tree(child)
def csv(name,data):
    with (out/(base+"-"+name+".csv")).open("w",encoding="utf-8-sig",newline="") as f:
        writer=DictWriter(f,fieldnames=data[0].keys())
        writer.writeheader()
        writer.writerows(data)
def micro(data):
    return [median(v)/1000 for v in zip(*data)]
def avg(data):
    return list(map(mean,zip(*data)))
def summary(data):
    return list(map(median,zip(*data)))
def result(x):
    a,b,c=x
    return f"{a:.2f} | {b:.2f} | {c:.2f} | {a/b:.2f}× | {(1-b/a)*100:.2f}%"
def row(mode,run,k,x):
    return dict(mode=mode,run=run,query=k,J4_us=x[0],J5_us=x[1],SQL_us=x[2],
                J4_div_J5=x[0]/x[1],reduction_pct=100*(1-x[1]/x[0]))

test=read(src/"native.json")
assert [len(t) for t in test["tests"].values()]==[8,11,16,17]
assert "One-Time Filter" in test["plan"] and "Function Scan" not in test["plan"]
assert "Bad checksums:  0" in (src/"checksums-native.txt").read_text()
for run in ("h-sf1","h-smoke","j-syntax","j4-syntax"):
    assert "Bad checksums:  0" in (src/("recheck-"+run+".log")).read_text()
inputs=[]
rollup=[]
stats=defaultdict(list)
modes={"prepared":"预编译复用","repeat":"重复提交相同 Cypher","new":"首次提交新文本","rotating":"轮换 1,024 个 ID"}
settings=None
manifest=read(Path("../i/manifest.json"))
for rn in (1,2,3):
    folder=src/("run"+str(rn))
    assert "Bad checksums:  0" in (folder/"checksums-sf1.txt").read_text()
    graph=read(folder/"load.json")
    assert graph["graph"]["build_vertex_roots"]==3181724
    assert graph["graph"]["build_edge_roots"]==180623
    assert len(graph["loaded"])==9 and all(manifest[k]["rows"]==v for k,v in graph["loaded"].items())
    d=read(folder/"samples.json")
    r=read(folder/"rotating.json")
    plans=read(folder/"plans.json")
    if rn==1:
        settings,cases,ids=d["settings"],d["cases"],d["ids"]
        old=d["j4_sql"]
        first_plan=plans["IS4-0"]["plans"][1]["Plan"]
    assert (settings,cases,ids,old)==(d["settings"],d["cases"],d["ids"],d["j4_sql"])
    assert len(cases)==8 and len(plans)==40 and len(d["usage"])==24
    assert all(generic+custom==185 for name,generic,custom in d["usage"])
    assert d["sides"]==["J4","J5","SQL"]
    assert (d["warm"],d["formal"],r["warm"],r["formal"])==(6,30,1,6)
    assert cases["IS4"]["cypher"]==Path("../h/queries/IS4.cypher").read_text()
    for k in cases:
        for i in range(5):
            p=plans[f"{k}-{i}"]
            assert p["result"]==ids[k][i]
            assert [x["Plan"]["Actual Rows"] for x in p["plans"]]==[0 if k=="Miss" else 1]*3
            native=list(tree(p["plans"][1]["Plan"]))
            assert any(n.get("Index Name")=="vertex_lookup" for n in native)
            assert any("One-Time Filter" in n for n in native)
            assert not any(n["Node Type"] in ("Function Scan","Custom Scan","Nested Loop","Hash Join","Merge Join") for n in native)
    for mode,label in modes.items():
        rotated=mode=="rotating"
        source=r if rotated else d
        rounds=r["times"] if rotated else d["times"][mode]
        data=defaultdict(list)
        order=defaultdict(list)
        formal=source["formal"]
        assert len(rounds)==formal+source["warm"]
        for j,batch in enumerate(rounds):
            keys={(s[0],s[1]) for s in batch}
            assert len(keys)==len(batch)==(1024 if rotated else 40)
            if j==0:
                first=keys
            assert keys==first
            for k,i,perm,*timing in batch:
                assert min(timing)>0 and len(timing)==3
                if j>=source["warm"]:
                    data[k,i].append(timing)
                    order[k,i].append(perm)
        points=defaultdict(list)
        for (k,i),samples in sorted(data.items()):
            assert len(samples)==formal and sorted(order[k,i])==sorted(list(range(6))*(formal//6))
            x=micro(samples)
            points[k].append(x)
            inputs.append(dict(**row(mode,rn,k,x),key=i if rotated else cases[k]["keys"][i],
                               samples=formal,expected_hash="" if rotated else ids[k][i]))
        assert all(len(a)==(512 if rotated else 5) for a in points.values())
        assert set(points)==({"IS4","Profile"} if rotated else set(cases))
        trial={k:avg(vals) for k,vals in points.items()}
        trial["All"]=avg(trial.values())
        for k,x in trial.items():
            stats[mode,k].append(x)
            rollup.append(row(mode,rn,k,x))
overall={key:summary(values) for key,values in stats.items()}
for (mode,k),x in overall.items():
    rollup.append(row(mode,"median",k,x))
csv("inputs",inputs)
csv("summary",rollup)
for mode in modes:
    print(mode,"All",result(overall[mode,"All"]),"IS4",result(overall[mode,"IS4"]))
    print([result(x) for x in stats[mode,"All"]])

p4,p5,sql=overall["prepared","All"]
s4,s5,_=overall["prepared","IS4"]
per=[x[0]/x[1] for x in stats["prepared","All"]]
lines=[]
def add(t=""):
    lines.append(t)
def table(data):
    add("| 范围 | J4 µs | J5 µs | 直接 SQL µs | J4 / J5 | 时延降低 |")
    add("|:---|---:|---:|---:|---:|---:|")
    for k,x in data:
        add("| "+k+" | "+result(x)+" |")
    add()
add("# pgadj 0.8-J5 · 纯 C 单点查询")
add()
add(f"**预编译复用时，J5 单点时延从 J4 的 {p4:.2f} µs 降至 {p5:.2f} µs，降低 {100*(1-p5/p4):.2f}%。** 三次独立建库的加速比为 {min(per):.2f} 至 {max(per):.2f} 倍。相同投影的直接 SQL 为 {sql:.2f} µs，J5 尚有 {p5-sql:.2f} µs 的差距。")
add()
add("这次只验证按属性等值定位顶点。使用 SF1 全部 3,181,724 个顶点和 180,623 条 KNOWS 边建图。查询不读取边，结论限于单点路径。未进行完整的 33 项遍历测试，也未重新计时 Neo4j。")
add()
add("## 端到端表现")
add()
table((modes[m],overall[m,"All"]) for m in modes)
add("前三行各有 8 类查询、每类 5 组输入。最后一行单独轮换 512 位 Person、256 条 Post 和 256 条 Comment，使用 Profile 与 IS4 两种查询。所有数值均为客户端发出请求至收完类型化结果行的时间。")
add()
add("## 原始 SF1 IS4")
add()
add("IS4 是 21 条 SNB 静态读查询中的单点查询。采用仓库中的原始 Cypher 与 5 组归档参数，全部匹配此前保存的 Neo4j Block 结果。轮换实验使用相同的查询和另外采样的 512 个消息 ID，与直接 SQL 及 J4 比对。")
add()
add("```cypher")
add(cases["IS4"]["cypher"].strip())
add("```")
add()
table((modes[m],overall[m,"IS4"]) for m in modes)
add("J4 的 IS4 规则会按 VID 为时间、内容和图片生成属性子查询。J5 在同一条顶点记录上直接投影所需列并执行 COALESCE。总加速包括计划结构、参数处理和运行时差异，无法归因于单独去掉 Python 或 JSON。")
add()
add("## 8 类查询逐项比较")
add()
desc={"IS4":"IS4 原始消息","ID":"外部 ID","Names":"姓名双列","Profile":"人物七列","Where":"WHERE 等值查找","Miss":"不存在的 ID","Comment":"评论内容与时间","Image":"图片回退"}
for mode in ("prepared","repeat","new"):
    add("### "+modes[mode])
    add()
    table((desc[k],overall[mode,k]) for k in cases)
add("## 三次独立建库的结果")
add()
table((modes[m]+" · "+str(i),x) for m in modes for i,x in enumerate(stats[m,"All"],1))
add("## 执行链路")
add()
add("- J4 对照来自 eee7ccc，运行原有 pgadj.cypher_rows 类型化接口。共用同一服务器和堆表。旧版使用 PL/Python、JSONB 参数和 SQL 生成。")
add("- J5 使用 pgadj.cypher_native，在 post_parse_analyze_hook 中把 AGE 派生的 C 语法树直接转换为 PostgreSQL Query，使用实际列的类型和权限信息。执行端为 PostgreSQL 原生计划。没有中间 JSON 计划、生成 SQL、第二次 SQL 解析或 PL/Python 回退。")
add("- 三次共核对 120 组静态输入计划。J5 全部使用 vertex_lookup 属性索引，并通过一次模型检查验证绑定。小表测试允许优化器选顺序扫描。该路径没有邻接读取、图 JOIN 或 TwoHop 算子。")
add("- 入口能力限定在一个带标签的顶点、注册键等值条件、附加等值条件、单一命名参数、类型化属性投影和同类型 COALESCE。仅适用于管理员及冻结图，模型替换后可能需要重新 PREPARE。")
add()
add("## 测试与验收")
add()
add("| 阶段 | 验收内容 | 结果 |")
add("|:---|:---|:---|")
for k,description in zip("ABCD",("核心扩展独立运行与入口识别","标签、映射、WHERE 与空值","非法语法、类型和越界路径","参数复用、权限边界与旧计划保护")):
    add(f"| J5-{k} | {description} | {len(test['tests'][k])} 项通过 |")
add("| J5-E | 40 组输入与 3 种执行方式 | 三次建库均与 J4 和直接 SQL 一致 |")
add("| J5-F | 轮换参数 | 每库 1,024 个键均通过三方校验 |")
add()
add("独立核心实例未安装 PL/Python。每次从头加载 SF1 时都在引入 J4 对照扩展之前检查 IS4 首个答案。旧版 H 通用图、J1–J3 解析和 J4 绑定回归均已通过。停库页面校验未发现错误。")
add()
add("## 统计口径")
add()
add("- PostgreSQL 18.7，CPU 0、1，8 GiB 内存限额。shared_buffers 512 MiB，work_mem 32 MiB，JIT 和并行查询关闭，fsync 开启。数据与索引在磁盘，单客户端通过 Unix socket 访问。只做热测。")
add("- 预编译模式先 PREPARE，再更换参数 EXECUTE。重复提交模式发送相同 Cypher 文本并替换输入值，J4 可以复用内部计划。首次提交模式用唯一注释改变查询文本，使两版处理新文本。数据页保持预热。")
add("- 每组固定输入预热 6 轮，正式 30 轮。按输入随机排序，三方各自先执行的次数相等。轮换实验预热 1 轮，正式 6 轮，每个输入覆盖全部 6 种顺序。分别核对三方逐行结果，校验时间不计入时延。")
add("- 每个输入先取正式轮次中位数，再在本次建库内等权平均。对每一列取三次独立建库的中位数后计算加速比，最后四舍五入。直接 SQL 使用等价的手写投影，便于评估剩余空间。")
add()
add("## TwoHop 的取舍")
add()
add("单点查询无需走边。后续多跳优先用通用 Expand 组合表达，保留边身份、方向、路径重复性和空值语义。现有 J4 的 two_hop 可以继续作为对照。只有语义等价且成本更低，才值得让物理优化器融合两个 Expand。不要让 Cypher 前端依赖固定跳数的算子。")
add()
md="\n".join(lines)
(out/(base+".md")).write_text(md)

css='\n*{box-sizing:border-box}html{background:#f7f9fb;color:#182f41;font:16px/1.75 system-ui,"Noto Sans CJK SC",sans-serif;font-variant-numeric:tabular-nums}body{margin:0}main{max-width:1160px;margin:auto;padding:0 36px 64px}\nnav{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:20px 0 37px}a{color:#006961;text-underline-offset:3px}nav a{background:#e4f1f0;border-radius:6px;padding:6px 12px;text-decoration:none;font-size:14px;font-weight:560}nav a:last-child{background:#174464;color:white}nav a:hover{box-shadow:0 0 0 2px #087d72}\n.eyebrow{color:#0b7361;font:bold 13px/1.3 ui-monospace,monospace;letter-spacing:.12em}h1{font-size:clamp(25px,3.6vw,40px);line-height:1.33;letter-spacing:-.03em;margin:14px 0 25px}h2{margin:40px 0 12px;font-size:23px}p,li{max-width:92ch}ul{padding-left:21px}li{margin-bottom:12px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:26px}.metrics div{border:1px solid #d5e2e6;border-top:3px solid #347495;background:white;padding:16px 20px;border-radius:8px;color:#445d70;font-size:14px}.metrics div:first-child{border-top-color:#008775}.metrics div:last-child{border-top-color:#c07122}.metrics b{font-size:clamp(21px,2.6vw,32px);display:block;color:#102f49}.metrics small{font-size:14px}\n.grid{border:1px solid #d4e0e5;border-radius:9px;overflow-x:auto;background:white;margin:16px 0}table{width:100%;font-size:14px;border-collapse:collapse}td,th{padding:10px 12px;text-align:right;white-space:nowrap}td:first-child,th:first-child{position:sticky;left:0;text-align:left;font-weight:650;background:inherit}th{background:#19394d!important;color:white;font-size:13px}tr{background:white}tr:nth-child(even){background:#f2f7fa}tr:hover{background:#e0f1f0}td:nth-child(4){font-weight:600}details{border:1px solid #d7e2e8;border-radius:7px;background:white;padding:9px 15px;margin:7px 0;scroll-margin:15px}summary{font-weight:650;cursor:pointer}summary span{float:right;font:14px/2 ui-monospace,monospace;color:#246470}pre{background:#112e40;color:#e5f4f7;font:13px/1.6 ui-monospace,monospace;white-space:pre-wrap;overflow-wrap:anywhere;padding:18px;border-radius:6px;max-height:480px;overflow:auto}details:target{border-color:#118a7d}\n@media(max-width:750px){main{padding:0 14px 36px}.metrics{grid-template-columns:repeat(2,1fr);gap:8px}.metrics div{padding:10px}.metrics small{font-size:12px}nav{padding-bottom:23px}nav a{font-size:13px;padding:4px 7px}summary span{font-size:12px}td,th{padding:10px 8px}}\n@media print{body{background:white}nav,details{display:none}main{padding:0}.grid{overflow:visible}td,th{padding:5px;font-size:10px}tr,section{break-inside:avoid}}\n'
import re
body=subprocess.run(["pandoc","-f","gfm","-t","html","--wrap=none"],input=md,text=True,
                    capture_output=True,check=True).stdout
body=re.sub(r"<colgroup>.*?</colgroup>","",body,flags=re.S)
body=body.replace("<table>",'<div class="grid"><table>').replace("</table>","</table></div>")
body=body.replace("<h1",'<div class="eyebrow">PGADJ &nbsp; / &nbsp; POSTGRESQL 18 &nbsp; • &nbsp; J5</div><h1',1)
cards='<section class="metrics">'
for caption,num,remark in [("核心验收","52 / 52","独立实例 · 无 PL/Python"),
                            ("预编译加速",f"{p4/p5:.2f}×",f"{p4:.2f} → {p5:.2f} µs"),
                            ("SF1 · IS4",f"{s4/s5:.2f}×","原始 Cypher · 预编译"),
                            ("轮换 ID",f'{overall["rotating","All"][0]/overall["rotating","All"][1]:.2f}×',"1,024 组动态输入")]:
    cards+=f"<div>{caption}<b>{num}</b><small>{remark}</small></div>"
body=body.replace("</h1>","</h1>"+cards+"</section>")
nav="".join(f'<a href="{base}{suffix}">{label}</a>' for suffix,label in [
    ("-summary.csv","逐项 CSV"),("-inputs.csv","输入明细"),(".md","Markdown"),(".zip","源码与测试证据")])
chart='<section class="plot"><h2>按执行方式查看</h2><label>执行方式　<select id="mode">'
for i,title in enumerate(modes.values()):
    chart+=f'<option value="{i}">{title}</option>'
chart+='</select></label><small>　客户端时延，单位 µs。越短越快。</small>'
for i,m in enumerate(modes):
    x=overall[m,"All"]
    chart+=f'<section class="series" id="mode{i}"'+(' hidden' if i else '')+'>'
    for v,title,color in zip(x,["J4","J5","SQL"],["#71879b","#007664","#5d80bc"]):
        chart+=f'<div class="bar"><b>{title}</b><i style="background:{color};width:{100*v/max(x):.3f}%"></i><strong>{v:.2f}</strong></div>'
    chart+='</section>'
chart+='</section>'
body=body.replace("<h2",chart+"<h2",1)
body+='<h2 id="trace">逐项查询与实际计划</h2><p>展开任意一项查看第 1 次建库中第一组输入的诊断。J4 展示规则生成的 SQL，J5 展示原生执行计划。</p>'
for k,item in cases.items():
    x=overall["prepared",k]
    body+=f'<details><summary>{desc[k]} <span>{x[0]:.2f} → {x[1]:.2f} µs</span></summary>'
    diag=read(src/"run1/plans.json")[k+"-0"]["plans"][1]["Plan"]
    for title,value in [("Cypher",item["cypher"]),("J5 · EXPLAIN ANALYZE",json.dumps(diag,ensure_ascii=False,indent=2)),
                        ("J4 · 生成 SQL",old[k]),("直接 SQL",item["sql"])]:
        body+=f'<details><summary>{title}</summary><pre>{escape(value.strip())}</pre></details>'
    body+="</details>"
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>pgadj J5 · 纯 C 单点查询</title><style>"""+css+"""
.plot{background:white;border-radius:10px;border:1px solid #d4e0e5;padding:12px 20px 20px;margin:20px 0}.plot h2{margin:0 0 10px}.plot small{color:#415e71}select{font:inherit;padding:4px;color:#12394a;border:1px solid #9eadbf;background:white;border-radius:5px}.bar{display:grid;grid-template-columns:48px 1fr 72px;align-items:center;gap:12px;margin:12px 0}.bar i{height:18px;border-radius:3px}.bar strong{text-align:right}
</style><main><nav>"""+nav+'<a href="#trace">查询与计划 ↓</a></nav>'+body+"""</main>
<script>document.querySelector('#mode').addEventListener('change',function(){document.querySelectorAll('.series').forEach((v,i)=>v.hidden=i!==Number(this.value))})</script></html>"""
assert page.count('<section class="series"')==4 and page.count("J5 · EXPLAIN ANALYZE")==8
(out/(base+".html")).write_text(page)
