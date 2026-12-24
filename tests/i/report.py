"""Offline validation. Run from tests/i, with Python assertions enabled."""

import csv, html, json, re, subprocess, sys, hashlib
from collections import defaultdict
from pathlib import Path
from statistics import mean, median

assert __debug__
out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
name = "pgadj-I"


def get(path):
    return json.loads(Path(path + ".json").read_text())


plans = get("results/plans")
cases = get("cases")
ref = get("neo-answers")
hot = get("results/hot")
ex = get("results/extra")
probe = get("results/probe")
stock = get("results/age-stock")
legacy = get("results/age")
gate = get("results/gate")
assert ex["reach_cases"] == 375 and ex["typed_rows"] == 56
assert gate["-1"] == [] and all(gate[str(i)][0]["Scans"] == 4 for i in range(4))
assert "Bad checksums:  0" in Path("results/checksums.txt").read_text()
assert len(cases) == 33 and set(stock) == set(legacy) == set(cases)
assert all(
    {k for k, v in z.items() if v["parser"] != "ok"} == {"IC1", "IC13", "IC14", "G11", "IC12"}
    for z in (stock, legacy)
)
assert not any(v.get("legacy_binder") == "ok" for v in legacy.values())


def key(t):
    return f"{t[0]}-{t[1]}"


def g3(z):
    return z["G3"]["diagnostic_ast"][0]["pattern"][0]["path"][1]["range"]


assert g3(stock)["function"] == ["vle"] and g3(stock)["args"][3:5] == [1, 3]
assert g3(legacy)["min"] == 1 and g3(legacy)["max"] == 3
inputs = [(k, i) for k, group in cases.items() for i in range(len(group))]
assert len(inputs) == 165 and set(map(key, inputs)) == set(plans) == set(ref)
dig = {
    k: hashlib.sha256(
        json.dumps(v, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()
    ).hexdigest()
    for k, v in ref.items()
}


def readhist(path, count):
    a = defaultdict(list)
    seen = set()
    for r in csv.DictReader(Path("results/" + path + ".csv").open()):
        t = (r["query"], int(r["case"]))
        assert dig[key(t)] == r["hash"] and (t, r["round"]) not in seen
        seen.add((t, r["round"]))
        a[t].append(int(r["ns"]) / 1e6)
    assert set(a) == set(inputs) and all(len(v) == count for v in a.values())
    return a


a = defaultdict(list)
assert (hot["warm"], hot["formal"], len(hot["samples"])) == (3, 7, 10)
for j, sub in enumerate(hot["samples"]):
    assert len(sub) == len(inputs) and {(k, i) for k, i, _, _ in sub} == set(inputs)
    for k, i, t, h in sub:
        assert dig[key((k, i))] == h and t > 0
        if j >= 3:
            a[k, i].append(t / 1e6)
data = [a, readhist("e10", 8), readhist("block", 3)]


def nodes(z):
    yield z
    for p in z.get("Plans", []):
        yield from nodes(p)


def paths(t):
    return [
        p
        for p in nodes(plans[key(t)]["physical"]["Plan"])
        if p.get("Custom Plan Provider") == "PgAdjDistinct"
    ]


def writefile(suffix, rows):
    with (out / (name + "-" + suffix + ".csv")).open("w", newline="") as f:
        w = csv.DictWriter(f, list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def stats(t):
    return [median(d[t]) for d in data]


def summary(k, x, y, z):
    return dict(
        query=k,
        pgadj_ms=round(x, 6),
        e10_ms=round(y, 6),
        block_ms=round(z, 6),
        pgadj_over_e10=round(x / y, 4),
        pgadj_over_block=round(x / z, 4),
    )


detail = []
for k, i in inputs:
    t = k, i
    entry = summary(k, *stats(t))
    entry.update(
        case=i,
        params=json.dumps(cases[k][i], ensure_ascii=False),
        minimum_ms=min(a[t]),
        maximum_ms=max(a[t]),
        ops=" ".join(o["op"] for o in plans[key(t)]["operators"]),
        custom_paths=" ".join(str(p["Planned path"]) + "->" + str(p["Effective path"]) for p in paths(t)),
        hash=dig[key(t)],
    )
    detail.append(entry)
writefile("inputs", detail)
qs = [p + str(i) for p, n in [("IC", 14), ("IS", 7), ("G", 12)] for i in range(1, n + 1)]
av = {k: [mean(col) for col in zip(*(stats((k, i)) for i in range(5)))] for k in qs}
writefile(
    "summary",
    [
        dict(
            **summary(k, *av[k]),
            custom_cases=sum(bool(paths((k, i))) for i in range(5)),
            age_grammar=stock[k]["parser"],
        )
        for k in qs
    ],
)
tot = [sum(col) for col in zip(*av.values())]
wins = [sum(v[0] < v[j] for v in av.values()) for j in (1, 2)]
ncustom = sum(bool(paths(t)) for t in inputs)
print("ms", tot, "wins", wins, "plans", ncustom)


def rows():
    for k in qs:
        x, y, z = av[k]
        yield f"| {k} | {x:.3f} | {y:.3f} | {z:.3f} | {x / y:.2f} | {x / z:.2f} | {sum(bool(paths((k, i))) for i in range(5))}/5 |"


def probe_rows():
    for v in probe:
        i = v["case"]
        x = a["IC5", i]
        m = v["bounded_memberships"]
        yield f"| {i} | {v['seeds']:,} | {'≥65,537' if m == 65537 else format(m, ',')} | {median(x):.2f} | {min(x):.2f}–{max(x):.2f} |"


age = "https://github.com/apache/age/blob/2c8be68f4559a9acb78733bbb3a2fa22c98ac80e/src"
parser = age + "/backend/parser"
s = f"""# pgadj 0.8-I · Cypher 解析与 V7 只读执行能力迁移

实验基于 PostgreSQL 18.7，使用 SF1 静态读负载。**33 条模板、165 组参数、1,155 次正式执行全部通过结果校验。** 这是查询覆盖的结果。V7 各优化分支的性能等价尚未达到，通用 Cypher 和在线更新也未完成。

## Apache AGE 的解析器能直接用吗

AGE 自带 Cypher 前端，含 Flex 词法、Bison 语法、AST、语义分析和 PostgreSQL 查询树转换。对 pgadj 最有价值的是原始模式的表示、变量作用域检查和与 PostgreSQL 规划器的连接方式。

| 对照 | 同一批 33 条项目模板 | 测量范围 |
|---|---:|---|
| Apache AGE `2c8be68` 的原版词法和语法 | 28 通过 | 从原始规则重新生成 C 代码，调用 `parse_cypher`。未执行 AGE |
| V7 归档中的 AGE 派生解析器 | 28 通过 | 语法动作保留变长路径上下界 |
| V7 早期 C 绑定器 | 上述 28 条中 0 条通过 | 仅检查原模板能否绑定，未执行它生成的 SQL |
| V7 后期派生的 pgadj Python 前端和本轮 SNB 绑定 | 33 通过 | PostgreSQL 内的 PL/Python3u，执行并核对参数结果 |

前两行的 5 个失败相同。IC1、IC13、G11 在 `shortestPath` 处报错，IC14 在 `allShortestPaths` 处报错，IC12 在 `[:HAS_TYPE|IS_SUBCLASS_OF*0..]` 的 `|` 处报错。本实验只检验该提交下原模板的语法可接受性，不能推断 AGE 所有版本或等价改写的能力。测试桥接代码只导出部分 AST 字段。

### 适合复用的代码

| AGE 源码 | pgadj 的接法 |
|---|---|
| [ag_scanner.l]({parser}/ag_scanner.l) 和 [cypher_gram.y]({parser}/cypher_gram.y) | 复用 token、标识符、参数、注释和错误位置。补全上述三处语法，保留最短路径、方向、上下界和关系类型集合 |
| [cypher_nodes.h]({age}/include/nodes/cypher_nodes.h) | 参考匹配、节点、关系、路径、WITH 和 RETURN 的节点表示。通过适配层把新旧 AST 转成同一逻辑表示 |
| [cypher_clause.c]({parser}/cypher_clause.c) 与 [cypher_expr.c]({parser}/cypher_expr.c) | 借鉴变量可见性、OPTIONAL MATCH 的空值语义和表达式检查。表、列、标签及类型解析交给 pgadj 自己的绑定器 |
| [cypher_analyze.c]({parser}/cypher_analyze.c#L383) | 参考 `post_parse_analyze_hook` 识别 FROM 中的 `cypher()`，将函数范围表项转换为子查询，让规划器看到图算子并与 SQL 一起选路 |

**解析与执行的分界**。例如 G3 的 `[:KNOWS*1..3]` 应保留为关系类型 KNOWS、双向、最少 1 跳、最多 3 跳。原版 [simple_path]({parser}/cypher_gram.y#L1396) 会进入 [build_VLE_relation]({parser}/cypher_gram.y#L3295)，提前构造 AGE 专用的函数表达式。这次实测观察到原版 AST 的函数名是 `vle`，参数中包含 1 和 3，V7 分支的范围节点直接给出 `min=1` 和 `max=3`。pgadj 可借用前端并保留原始约束，在确认只需要去重终点、排除起点且不消费路径时才引入 BFS。若要输出路径或保留重数，提前去重会改变答案。

V7 归档中有两套实现。旧的 C 实验用 AGE 派生语法，后期 E10 基准沿用 `cy77.Parser` 系列的手写 Cypher 解析器和 `compilerM` 规则，在数据库后端运行。0.8-I 沿用 `cypher/parser.py`。本轮没有把 AGE 安装到 pgadj，也没有将 C 语法探针接到正常执行入口。

## 迁移了什么

1. `pgadj.cypher` 和 `pgadj.cypher_rows` 接受语句文本及参数。解析、绑定、图模式改写后，服务端用 SPI 准备参数化 SQL，复用会话内的编译结果。诊断入口 `pgadj.cypher_plan` 可查看内部 SQL。外层仍是函数入口，没有实现直接把原生 AST 注入 PostgreSQL 规划器。
2. `cypher/snb.py` 和 `cypher/snb.sql` 在专用 SNB 映射下移植 V7 的读侧规则，包括有限候选、时间过滤顺序、批量展开、双游标两跳、相同边排除、分组计数、前缀复用和部分因子化。用度数和二跳量估计工作量，IC2、IC5、IC11 等支持不同执行顺序。规则按查询结构及已知约束匹配。部分改写仍依赖生成 SQL 的形状，泛化能力待验证。
3. `src/access/reach.c` 为满足条件的 `pgadj.reach` 接入 PostgreSQL 路径竞争。候选包括函数扫描、逐个返回、最多 128 个一批和按 VID 排序后最多 512 个一批。执行时可按当前层宽度切换。`src/storage/reach.inc`、`multi.inc`、`reduce.inc` 实现读取、双跳、最短路径前驱图和分组。原生图遍历读 NODE、Relationship XD 与 Dense，点边仍在两张 heap。
4. 165 份独立的 `EXPLAIN ANALYZE` 中有 **{ncustom} 份**在可见计划树里包含 `PgAdjDistinct`。其余查询可能使用其他原生函数，SQL 聚合和连接仍由 PostgreSQL 处理。函数内部嵌套的计划不会全部出现在外层。单独取得的诊断计划不能代替每次计时的逐次追踪。

**尚未等价的部分**。未逐一移植旧成本常量与全部特化的物理内核，G3–G5 使用可流式返回去重终点的扫描再计数，IC10 和 IC14 仍有 SQL 聚合。部分属性仍走关系索引或 heap，不能把全链路差额归给解析或图索引。SNB 规则依赖固定的表、视图、边类型编号、唯一性与 VID 范围，不能直接套用到任意业务图。只验证冻结图、主库、受信任管理员及非 SERIALIZABLE 快照。

## 逐项端到端热测

0.8-I 在 **{wins[0]}/33** 项上耗时低于 V7 E10，在 **{wins[1]}/33** 项上低于历史 Neo4j Block。各项等权的时延和依次为 **{tot[0]:.2f}、{tot[1]:.2f}、{tot[2]:.2f} ms**。当前约为 E10 的 **{tot[0] / tot[1]:.2f} 倍**。Block 的总和受 IC3、IC5、IC6 影响很大，不能用这个比例推断每条查询的表现。

单位为 ms。每组参数先取正式轮中位数，再等权平均五组。比值是当前时延除以对应历史时延，小于 1 表示当前耗时低。最右列是在独立计划中出现 `PgAdjDistinct` 的参数组数。

| 查询 | 0.8-I | E10 历史 | Block 历史 | I/E10 | I/Block | 自定义去重扫描 |
|---|---:|---:|---:|---:|---:|---:|
{chr(10).join(rows())}

## 哪些地方还值得优化

与 E10 相比，IC5、IC8、IC1、IC10 四项合计增加 {sum(av[k][0] - av[k][1] for k in ("IC5", "IC8", "IC1", "IC10")):.1f} ms。尤其 IC8 和 IC1 也慢于 Block。优先剖析 IC5 分组和 IC8 中间结果，再逐项测量 IC1 的候选缩减与 IC10 的属性、聚合成本。G2 快于 E10，G3–G5 慢于 E10，宜单独对照只计数内核与逐行返回的开销。现有计时无法判定语法实现占比。

### IC5 参数敏感性

| 参数编号 | 去重候选人 | 日期过滤后成员关系 | 热测中位 ms | 七轮范围 ms |
|---|---:|---:|---:|---:|
{chr(10).join(probe_rows())}

`probe.py` 另行重建候选规模。自动策略在起点集合超过 64 人时先检查有日期限制的成员关系。最多探测 65,537 条，超过 65,536 时转完整图分组。编号 2 达到上限，编号 0 无匹配。策略差异与时延差异相关，仍需固定同一输入多轮切换策略做因果对照。`extra.json` 的策略测试只验证结果，单次耗时不计入排名。

## 可复核的测试条件

- 31 个 SF1 原始文件逐一验证解压后 SHA-256，共 3,181,724 个点和 17,256,038 条边。IC1–IC14、IS1–IS7 加 12 条专项测试。沿用 H 的 IC1 与 IS7 空值判断、IS2 同时间戳按 messageId 降序的口径，原文见查询目录中的 .original 文件。静态单客户端，不含写入、官方驱动调度或吞吐认证。
- PostgreSQL 18.7，CPU 0、1，shared_buffers 1 GiB，work_mem 32 MiB，fsync 开启，JIT 与并行查询关闭。heap、索引及 WAL 使用工作区磁盘。仅建库临时排序可使用共享内存，正式会话重置临时表空间。NODE、RXD、Dense 主文件合计 {sum(v for k, v in ex["sizes"] if k.startswith(("node_", "rxd_", "dense_"))) / 2**20:.1f} MiB。另有 ID、标签和属性索引，无 src/dst 邻接 B-tree。
- 3 轮预热后测 7 轮，按固定种子每轮打乱 165 组输入，未剔除慢样本。计时含本地执行、取回和结果解码，校验、探针及 EXPLAIN 在计时外。预热是固定轮数，未按波动阈值延长。
- E10 与 Neo4j Block 复用历史实际记录，每组分别有 8 和 3 个样本。三方各输入对应的规范化结果摘要一致。采集日期、会话与编译缓存、事务边界、客户端和物理布局存在差别，不能当成同机同期严格配对的性能结论。
- 新增 375 组遍历交叉校验，覆盖 3 个方向、5 种深度、5 组起点和 5 种扫描设置。另验收相关子查询重扫、LIMIT 提前停止、断路、平行边、双谓词、空候选、缺失 VID、直接 TID、分组和时间策略。独立复跑原 H 的 smoke 和 SF1 子图，均通过。主实例停库检查 {int(re.search("Blocks scanned: +([0-9]+)", Path("results/checksums.txt").read_text())[1]):,} 个块，坏校验和为 0。

详见源码包内 `tests/i/README.md`。`results/hot.json` 保存全部轮次，`plans.json` 保存 165 份独立计划，`age-stock.json` 和 `age.json` 分别保存两个解析探针的输出。
"""

md = out / (name + ".md")
md.write_text(s)
content = subprocess.check_output(
    ["pandoc", str(md), "-f", "gfm", "-t", "html5", "--no-highlight", "--wrap=none"], text=True
)
content = re.sub("<colgroup>.*?</colgroup>", "", content, flags=re.S)
content = content.replace("<table>", "<div class='scroll'><table>").replace("</table>", "</table></div>")

page = """<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj I · AGE 与 Cypher 只读迁移</title>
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
    page += f'<details class="query"><summary>{k}　{av[k][0]:.3f} ms</summary>'
    page += box("Cypher", Path("../h/queries/" + k + ".cypher").read_text().strip())
    if k == "G3":
        page += box("原版 AGE 语法的变长关系字段", pretty(g3(stock))) + box(
            "V7 保留的原始范围", pretty(g3(legacy))
        )
    page += box("参数", pretty(cases[k][0])) + box("图算子", pretty(z["operators"]))
    page += box("SQL 参数顺序", pretty(z["parameters"])) + box("服务端 SQL", z["sql"])
    page += (
        "<details><summary>PostgreSQL 执行计划</summary>"
        + box("EXPLAIN ANALYZE", pretty(z["physical"]))
        + "</details></details>"
    )
(out / (name + ".html")).write_text(page + "</main></html>\n")
