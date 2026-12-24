"""Regenerate the Chinese H report from verified counters, plans and latency CSV."""

import csv, html, json, re, shutil, subprocess, sys
from pathlib import Path

out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
name = "pgadj-H"
base = Path("results")
data = list(csv.DictReader((base / "summary.csv").open()))
plans = json.loads((base / "plans.json").read_text())
refused = json.loads((base / "unbound.json").read_text())
assert len(data) == len(plans) == 16 and len(refused) == 17
assert set(json.loads((base / "reads.json").read_text()).values()) == {0}
for suffix in ("summary", "inputs"):
    shutil.copyfile(base / (suffix + ".csv"), out / (name + "-" + suffix + ".csv"))

s = """# pgadj 0.8-H · 用 SQL 提交 Cypher 的端到端热测

**现在通过 PostgreSQL SQL 接口测试。** 调用方传入图名、Cypher 文本和参数。服务端负责解析、绑定、优化和执行。普通 psql 和 PostgreSQL 驱动可以直接调用函数。目前没有顶层 `MATCH` 命令和 Bolt 协议。

在已绑定的 SF1 子图 `social` 上，下例查询一个人的朋友和结识时间，按时间倒序返回。这是 IS3 的调用方式。

```sql
SELECT * FROM pgadj.cypher('social', $cy$
  MATCH (n:Person {id: $personId})-[r:KNOWS]-(friend)
  RETURN friend.id AS personId, friend.firstName AS firstName,
         friend.lastName AS lastName, r.creationDate AS friendshipCreationDate
  ORDER BY friendshipCreationDate DESC, toInteger(personId) ASC
$cy$, '{"personId":32985348839299}'::jsonb);
```

| 入口 | 返回内容 | 用途 |
|---|---|---|
| `pgadj.cypher` | 每行一个 JSONB | 客户端无需预先声明列 |
| `pgadj.cypher_rows` | 按调用端声明的 PostgreSQL 列返回 | 固定投影，减少结果编码开销 |
| `pgadj.cypher_plan` | 参数顺序、图算子、生成的 SQL、PostgreSQL 计划 | 第四个参数为 true 时会执行查询并采集缓冲区统计 |

## 这轮验证了什么

33 条模板均可解析。**16 条完成端到端执行**，包括 5 条 SNB 只读查询及 11 条项目图专项。116 组输入共完成 5,760 次正式计时，全部通过结果校验。剩余 17 条在绑定或规划阶段明确报错。图来自 SF1，包含 35,387 个顶点和 458,693 条边，仅装入人员、标签、地理和组织及相关边。测试范围限于此子图，不能代表完整 LDBC SNB 或官方成绩。

- IC1 先筛候选人并限制前 20 个结果，再批量展开组织属性。JSON 入口由 38.149 ms 降到 4.167 ms。IC11 从国家反向扩展并批量处理，降至 1.977 ms。
- G10 从两个已绑定端点各展开一次，按共同邻居求交，保留同一匹配中边不能复用的约束。耗时由 13.629 ms 降到 1.201 ms。
- 简短查询的接口成本仍然明显。IS3 返回普通列用时 1.452 ms，JSON 用时 1.698 ms，同轮手写 SQL 为 0.787 ms。差值同时包含计划、执行、结果转换及客户端开销，无法单独归因于回表或语法解析。
- 首版与最终版分别测量。IS3、G7、G12 的 JSON 点估计略慢，最大增幅约 3.4%。没有对这些小差异做显著性判断。

## 逐项时延

单位为毫秒，越小越好。每个输入先取正式轮次的中位数，再按查询对输入等权平均。降幅按首版 JSON 与最终 JSON 计算，负值表示变慢。空缺代表没有相同条件下可复用的对照。

| 查询 | 输入数 | 首版 JSON | 最终 JSON | 降幅 | 最终普通列 | G8 手写 SQL | Neo4j Block 历史 |
|---|---:|---:|---:|---:|---:|---:|---:|
"""
for r in data:
    values = [r["query"], r["inputs"]]
    for k in ("initial_ms", "cypher_ms", "saved_pct", "typed_ms", "sql_ms", "block_ms"):
        x = r[k]
        values.append("—" if not x else f"{float(x):.1f}%" if k == "saved_pct" else f"{float(x):.3f}")
    s += "| " + " | ".join(values) + " |\n"
s += """
**对照如何读。** G8 手写 SQL 在本轮同一引擎与数据上执行，也走 pgadj 原生算子。只有 IS1、IS3、IC1、IC11 有这项对照。对应的 Neo4j Community 2026.11.0 Block 数据复用历史测试，每组输入 16 次正式样本，已核对 Cypher 文本、结果行数和摘要。两端客户端协议、驱动、数据库内存分配与测试时间不同，历史数据仅作参考，不能推断纯索引的相对速度。本轮未测试独立 B-tree 方案。

## 从语法到执行

1. **解析和绑定**　复用 0.7 的有限只读语法，根据 `bind_cypher` 注册的标签、关系类型、属性及对应的 Heap 列解析语义。登记时扫描源表，采集标签行数、属性不同值计数和关系端点标签分布。
2. **优化**　按语法结构和统计信息选择候选集、反向展开、去重、延迟投影与批量展开。参数以占位符传递。PostgreSQL 对候选 CustomPath 和常规路径继续比较成本。计时外的计划检查中，IC1 的 8 组输入均使用 `pgadj candidates`，IC11 的 16 组输入均使用常规 `bfs_candidates` 函数路径。另做选路切换测试，切换后答案一致。
3. **执行**　可选扩展 `pgadj_cypher` 通过 PL/Python 和 SPI 调用 PostgreSQL，聚合、连接和排序由 PostgreSQL 处理，邻接展开、顶点属性读取、BFS 及双向最短距离由 pgadj C 算子执行。沿用 G8 的 NODE、Relationship XD 和 Dense，完整点边仍在 Heap。没有新增 Store，也没有强制回表。查询起点的属性检索仍可使用 B-tree。
4. **缓存和限制**　每个会话的各入口最多缓存 128 个参数化计划，按图代次、绑定修订号、查询文本和参数类型复用，不缓存结果。SPI 每批提取 128 行，部分图算子仍物化中间结果。PL/Python 为不受信任语言，扩展限制管理员在隔离实验库使用。图索引存在时源表写入受限。

## 验收与热测条件

- PostgreSQL 18.7、两个绑定 CPU、128 MiB shared_buffers、8 MiB work_mem，禁用 JIT 和并行查询。磁盘库经本地 Unix 套接字访问。每组预热 8 轮，再测 20 轮。每轮 116 个 JSON 请求、116 个普通列请求和 56 个 SQL 对照，随机化顺序并在相邻轮次反转组内顺序。
- 两个 Cypher 入口每次均传入查询文本和参数。热测包含会话计划复用、数据库执行、取回全部结果与客户端解码。结果摘要校验和单独的 EXPLAIN ANALYZE 在计时外。计时后复跑 116 组输入，计划的 Shared Read Blocks 均为 0，不能据此认定所有样本均无 I/O。
- 语法与绑定测试覆盖动态标签、错误参数、空结果和绑定变更。展开测试含平行边、禁止复用边、可选匹配与空值。双向最短距离通过 1,152 组小图对照。优化器新增重复输入、分页、聚合、前 20 名并列、可见性降级与缓存失效测试。G8 回归输出与基线一致，各阶段停库校验无坏块。

## 还缺哪些查询

下表按首个阻塞原因分组。补齐这一项后仍可能需要其他算子。

| 查询 | 当前阻塞 |
|---|---|
| IS4、IS5、IS6、IS7、IC2、IC7、IC8、G8 | 缺少 Message 或 Comment 顶点标签 |
| IC4 | 缺少 Post 顶点标签 |
| IS2、IC5 | 关系类型无法绑定 |
| IC3 | 表达式缺少 IN |
| IC6、IC9、IC10、IC12 | 当前有界 BFS 只处理排除起点且随后对终点去重的模式 |
| IC14 | 只实现最短距离，尚不能枚举全部最短路径并计算权重 |

优先补齐消息、帖子、评论、论坛和标签分类的映射与关系，随后扩展变长匹配、集合谓词及最短路径枚举。复验命令与安装示例见源码包内的 README。逐输入结果、所有原始样本、拒绝原因及计划保存在 `tests/h/results`。
"""
md = out / (name + ".md")
md.write_text(s)
content = subprocess.check_output(
    ["pandoc", str(md), "-f", "gfm", "-t", "html5", "--no-highlight", "--wrap=none"], text=True
)
content = re.sub("<colgroup>.*?</colgroup>", "", content, flags=re.S)
content = content.replace("<table>", "<div class='scroll'><table>").replace("</table>", "</table></div>")

page = """<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj H · 只读 Cypher</title>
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
cases = json.loads((base / "cases.json").read_text())


def box(k, v):
    return "<strong>" + k + "</strong><pre>" + html.escape(v) + "</pre>"


def pretty(x):
    return json.dumps(x, ensure_ascii=False, indent=2)


for row in data:
    k = row["query"]
    z = plans[k][0]
    page += f'<details class="query"><summary>{k}　{float(row["cypher_ms"]):.3f} ms</summary>'
    page += box("Cypher", Path("queries/" + k + ".cypher").read_text().strip())
    page += box("参数", pretty(cases[k][0]["args"])) + box("图算子", pretty(z["operators"]))
    page += box("SQL 参数顺序", pretty(z["parameters"])) + box("服务端 SQL", z["sql"])
    page += (
        "<details><summary>PostgreSQL 执行计划</summary>"
        + box("EXPLAIN ANALYZE", pretty(z["physical"]))
        + "</details></details>"
    )
(out / (name + ".html")).write_text(page + "</main></html>\n")
