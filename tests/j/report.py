"""Recompute all tables from archived test results. Run in tests/j with Python 3."""
from pathlib import Path
import json, html, hashlib, csv, sys, subprocess, re
from statistics import median,mean
from collections import defaultdict
assert __debug__
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True,exist_ok=True)
name="pgadj-J"
def read(p):
    return json.loads(Path(p+".json").read_text())
qs=[p+str(i+1) for p,n in [('IC',14),('IS',7),('G',12)] for i in range(n)]
plans=read("results/plans")
prior=read("../i/results/plans")
cases=read("../i/cases")
answers=read("../i/neo-answers")
trees=read("results/trees")
cost=read("results/parse_cost")
accept=read("results/acceptance")
assert len(qs)==len(trees)==len(cost)==33
assert accept['trace']==[0,1,1,2,2,3,3] and accept['ast_before_installing_plpython']
assert len(accept['errors'])==18 and len(accept['variants'])==14
assert read("results/storage")==read("../i/results/storage")
assert set(plans)==set(prior)==set(answers) and len(plans)==165
for k,z in plans.items():
    assert z["frontend"]=="pgadj-age-c" and z["cache_hit"]!=z["parsed_now"]
    for f in ("parameters","columns","sql","operators"):
        assert z[f]==prior[k][f]
for k in qs:
    assert sum(plans[k+"-"+str(i)]["parsed_now"] for i in range(5))==1
    assert hashlib.sha256(Path("../h/queries/"+k+".cypher").read_bytes()).hexdigest()==trees[k]['sha256']
    assert len(cost[k])==14
assert {k for k in qs if trees[k]["stage"]=="J2"}=={"IC1","IC12","IC13","IC14","G11"}
for suffix in ("","-syntax","-smoke","-sf1"):
    assert "Bad checksums:  0" in Path("results/checksums"+suffix+".txt").read_text()
def timings(directory):
    z=read(directory+"/hot")
    assert (z["warm"],z["formal"],len(z["samples"]))==(3,7,10)
    latency=defaultdict(list)
    for j,batch in enumerate(z["samples"]):
        assert {f"{q}-{i}" for q,i,t,h in batch}==set(plans) and len(batch)==165
        for k,i,t,h in batch:
            data=json.dumps(answers[f"{k}-{i}"],ensure_ascii=False,sort_keys=True,separators=(",",":"))
            assert h==hashlib.sha256(data.encode()).hexdigest() and t>0
            if j>=3:latency[k,i].append(t/1e6)
    return latency
orig=timings("../i/results")
current=timings("results")
def csvout(suffix,rows):
    with (out/(name+"-"+suffix+".csv")).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
p={k:[median(x)/1000 for x in zip(*cost[k])] for k in qs}
av={k:[mean(median(src[k,i]) for i in range(5)) for src in (orig,current)] for k in qs}
pold,pnew=[mean(x) for x in zip(*p.values())]
old,new=[sum(x) for x in zip(*av.values())]
gp=sum(x[1]<x[0] for x in p.values())
gh=sum(x[1]<x[0] for x in av.values())
csvout("summary",[dict(query=k,stage=trees[k]['stage'],old_parser_us=round(p[k][0],3),c_with_bridge_us=round(p[k][1],3),parse_ratio=round(p[k][1]/p[k][0],4),I_hot_ms=round(av[k][0],6),J_hot_ms=round(av[k][1],6),J_over_I=round(av[k][1]/av[k][0],4)) for k in qs])
csvout("inputs",[dict(query=k,case=i,parameters=json.dumps(cases[k][i],ensure_ascii=False),I_hot_ms=median(orig[k,i]),J_hot_ms=median(current[k,i]),J_min_ms=min(current[k,i]),J_max_ms=max(current[k,i]),J_samples_ms=json.dumps(current[k,i]),diagnostic_fresh=plans[f"{k}-{i}"]["parsed_now"]) for k in qs for i in range(5)])
print("us",pold,pnew,1-pnew/pold,gp,"ms",old,new,new/old-1,gh)
def rows():
    for k in qs:
        a,b=p[k]
        c,d=av[k]
        yield f"| {k} | {a:.1f} | {b:.1f} | {100*(b/a-1):+.1f}% | {c:.3f} | {d:.3f} | {100*(d/c-1):+.1f}% |"
print('\n'.join(rows()))

s=f"""# pgadj 0.8-J · AGE C 解析前端

**C 解析器已接入三个正式查询入口。** 33 条项目模板均通过语法树对照和端到端执行，165 组参数的规范化结果全部一致。这里的 J 覆盖解析器和现有绑定器之间的接入，绑定、查询改写和 SPI 执行仍使用 PL/Python。

| 验收项 | 实测 |
|---|---|
| J1 · 原先 AGE 可解析的模板 | 28/28，与 0.8-I 的逻辑语法树一致 |
| J2 · 增加的模板 | 5/5，覆盖 IC1、IC12、IC13、IC14、G11 |
| J3 · 接入现有绑定器 | 3 个入口均验证首次解析和重用，另通过 16 个合法变体、18 个拒绝用例 |
| 仅安装 pgadj 的隔离实例 | 在没有 AGE、PL/Python 的情况下解析 33 条模板 |
| SF1 静态只读 | 3 轮预热，7 轮正式计时，1,155 次正式执行均通过结果校验 |
| 新旧编译产物 | 165/165 组的参数化 SQL、输出列、参数名、图算子列表一致 |
| 存储结构 | NODE、RXD、Dense 主文件大小均与 I 相同，停库检查无校验错误 |

## 从查询文本到原生索引

```text
Cypher
  → Flex 词法分析和 Bison GLR 语法分析
  → C 语法树
  → pgadj 只读逻辑表示
  → 现有绑定器与优化规则
  → SPI 参数化 SQL 与 PostgreSQL 规划器
  → 适用的 CustomPath、CustomScan 或原生函数
  → NODE、Relationship XD、Dense 与 PostgreSQL heap
```

前端源自 [Apache AGE 2c8be68](https://github.com/apache/age/tree/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e/src/backend/parser)。保留原始关系类型集合、方向、最小和最大深度，避免在语法阶段生成 AGE 的 `vle` 调用。`shortestPath`、`allShortestPaths` 和普通变长遍历可据此选择不同执行算法。IC14 还需要路径列表推导和 `reduce`，IC12 需要 `[:HAS_TYPE|IS_SUBCLASS_OF*0..]`，G9 需要保留 EXISTS 的原始 MATCH 模式。

```sql
CREATE EXTENSION pgadj;
SELECT pgadj.cypher_ast($$
  MATCH path=shortestPath((s)-[:KNOWS*1..3]-(t))
  RETURN length(path) AS distance
$$);
```

`cypher_ast` 输出绑定前的逻辑树。它不查图、不执行查询。匿名变量和无上界深度用 null 表示。`pgadj.cypher`、`pgadj.cypher_rows` 和 `pgadj.cypher_plan` 共用同一套 C 前端。旧 Python 解析器只供独立测试，打包到扩展中的运行时不含 `class Parser`。未实现的语法或绑定会报错，不会回退。

## 怎样确认确实走了 C

小图测试在同一事务开启 `track_functions=all`，从 `pg_stat_xact_user_functions` 读取 `pgadj._cypher_ir` 的累计调用数。三个入口各以相同模板替换一次参数，观察值为 `0 → 1 → 1 → 2 → 2 → 3 → 3`。另用反引号标识符执行了旧解析器无法接受的真实查询，并核对顶点姓名和关系属性返回值。

独立采集的 165 份计划中，33 次首次编译，其余 132 次命中缓存。`frontend` 表示编译来源，`parsed_now` 只在当前诊断语句确实触发解析时为真。诊断入口使用独立会话缓存，计时阶段另外执行查询。

## 解析与端到端耗时

**解析**。33 条模板各自取样本中位数，再等权平均。旧 Python 解析器为 **{pold:.2f} µs**，新 C 路径为 **{pnew:.2f} µs**，降低 **{100*(1-pnew/pold):.1f}%**。其中 {gp} 条模板耗时更低。新路径计入 SPI 调用和逻辑树解码，旧路径直接调用同一后端中的 Python 解析器。每条模板先校验两者的树相同，再进行 4 轮预热和 14 轮配对采样，交替先后顺序，每个样本连续解析 8 次取均值。此项每次都重新解析，不计 SQL 规划、执行或客户端往返。

**端到端热测**。每组参数先取正式轮次中位数，再取每条查询 5 组参数的均值。33 项时延之和从 **{old:.2f} ms** 变为 **{new:.2f} ms**，变化 **{100*(new/old-1):+.1f}%**，有 {gh} 项耗时下降。I 是历史记录，J 是本轮重跑。稳定会话会复用编译结果，端到端变化无法归因于解析器。本轮没有重跑 Neo4j 或 B-tree。

| 查询 | Python 解析 µs | C 与转换 µs | 解析变化 | I 热测 ms | J 热测 ms | 热测变化 |
|---|---:|---:|---:|---:|---:|---:|
{chr(10).join(rows())}

## 范围与限制

- 采用 PostgreSQL 18.7，8 KiB 页面，CPU 0 与 1，shared_buffers 为 1 GiB，work_mem 为 32 MiB，关闭 JIT 和查询内并行。heap、索引和 WAL 在磁盘。建库的临时排序可以使用共享内存，查询计时使用默认临时表空间。
- 3,181,724 个点和 17,256,038 条边。包括 21 条 SF1 交互读模板与 12 条图专项。沿用 H 的 IC1 和 IS7 空值判断、IS2 时间相同时按 messageId 降序的口径。没有执行写入、官方驱动调度和吞吐认证。
- SF1 热测在同时安装 pgadj 与 pgadj_cypher 的实例上进行。随后把两个 C 函数的安装声明移到基础扩展，方便单独看语法树。最终安装顺序已用独立实例复验 33 条语法树、三个入口、小图和 H 的 SF1 子图。没有因声明归属变化重复全量热测。
- 支持范围是已验收的只读子集。SNB 仍依赖专用绑定，普通图受当前绑定器约束。实际执行需 pgadj_cypher 和 PL/Python3u。仍限受信任管理员、冻结图和非 SERIALIZABLE 主库快照。
- 后续若要彻底移除 PL/Python，需要继续迁移绑定器、规则与表达式，构造 PostgreSQL 查询树并让更多图操作参与原生路径竞争。

源码包的 `tests/j/results` 保留每条逻辑树、调用计数、配对解析样本、完整 165 份诊断计划和 10 轮端到端记录。`tests/j/README.md` 提供复现方法。
"""

md = out / (name + ".md")
md.write_text(s)
content = subprocess.check_output(
    ["pandoc", str(md), "-f", "gfm", "-t", "html5", "--no-highlight", "--wrap=none"], text=True
)
content = re.sub("<colgroup>.*?</colgroup>", "", content, flags=re.S)
content = content.replace("<table>", "<div class='scroll'><table>").replace("</table>", "</table></div>")

page = """<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj J · AGE C 解析前端</title>
<style>
*{box-sizing:border-box}body{margin:0;font:16px/1.78 system-ui,sans-serif;color:#172e40;background:#f4f6f7}main{margin:auto;max-width:1000px;padding:40px 56px 72px;background:#fff;border-top:5px solid #08786c}nav{display:flex;gap:9px;flex-wrap:wrap}nav a{font-size:14px;text-decoration:none;border:1px solid #c1d4d9;padding:4px 12px;border-radius:5px;color:#175452}nav a:hover{background:#eaf6f4}header{font:600 13px system-ui;letter-spacing:.14em;color:#08786c;margin:28px 0 5px}h1{font-size:clamp(23px,3.3vw,33px);margin:10px 0;line-height:1.43}h2{font-size:22px;margin:36px 0 12px;padding-top:16px;border-top:1px solid #d8e1e5}h3{font-size:18px}strong{color:#07685c}small{font-weight:400;color:#516473}p,li{overflow-wrap:anywhere}li{margin:10px 0}ul,ol{padding-left:24px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}td,th{text-align:right;padding:8px 10px;border-bottom:1px solid #dde5e8}td:first-child,th:first-child{text-align:left}th{background:#17384a;color:#fff}tr:nth-child(even){background:#f1f7f8}tr:hover{background:#e5f6ef}pre{padding:18px;overflow:auto;color:#dcf3ed;background:#152f40;border-radius:5px;font:14px/1.55 monospace;white-space:pre-wrap;overflow-wrap:anywhere}summary{cursor:pointer;color:#006c60}figure{font-variant-numeric:tabular-nums;margin:26px 0 0;background:#f4f8f9;padding:18px 22px;border-radius:8px}figcaption{display:flex;justify-content:space-between;font-weight:650;margin-bottom:12px}.row{display:grid;grid-template-columns:88px 1fr 56px;align-items:center;gap:12px;font-size:15px;line-height:2.3}.row b{text-align:right}.track{background:#e2eaed}.bar{background:#66808d;height:14px}.row:nth-child(3) .bar{background:#25829a}.row:nth-child(4) .bar{background:#058372}@media(max-width:680px){main{padding:20px 15px}figure{padding:14px}.row{grid-template-columns:70px 1fr 45px;gap:8px;font-size:14px}nav a{padding:4px 7px}h2{font-size:19px}}@media print{nav{display:none}main{padding:0}.scroll{overflow:visible}table{font-size:11px}figure,tr{break-inside:avoid}}
.query{margin:10px 0;padding:10px 14px;border:1px solid #d9e1e3;border-radius:5px}.query>summary{font-weight:650}button{font:inherit;color:inherit;border:0;cursor:pointer;background:transparent;padding:0}.scroll{margin:10px 0}.row{grid-template-columns:56px 1fr 64px}.row .bar{background:#067766}.row:nth-child(4) .bar{background:#82919e}</style><main><nav>"""
for suf, title in [
    (".zip", "源码与测试"),
    ("-summary.csv", "逐项汇总"),
    ("-inputs.csv", "逐输入明细"),
    (".md", "Markdown"),
]:
    page += f'<a download href="{name + suf}">{title}</a>'
page += "</nav><header>PostgreSQL 18 · SF1 · 只读原型</header>" + content
page += "<h2>逐项核对执行路径</h2><p>展开查看每项第一组输入的查询模板、参数、图算子、生成的参数化 SQL，以及计时外采集的 JSON 入口执行计划。</p>"


def box(k, v):
    return "<strong>" + k + "</strong><pre>" + html.escape(v) + "</pre>"


def pretty(x):
    return json.dumps(x, ensure_ascii=False, indent=2)


for k in qs:
    z = plans[k + "-0"]
    page += f'<details class="query"><summary>{k}　{av[k][1]:.3f} ms</summary>'
    page += box("Cypher", Path("../h/queries/" + k + ".cypher").read_text().strip())
    page += box("C 前端生成的 pgadj 逻辑树",pretty(trees[k]["ast"]))
    page += box("参数", pretty(cases[k][0])) + box("图算子", pretty(z["operators"]))
    page += box("SQL 参数顺序", pretty(z["parameters"])) + box("服务端 SQL", z["sql"])
    page += (
        "<details><summary>PostgreSQL 执行计划</summary>"
        + box("EXPLAIN ANALYZE", pretty(z["physical"]))
        + "</details></details>"
    )
(out / (name + ".html")).write_text(page + "</main></html>\n")
