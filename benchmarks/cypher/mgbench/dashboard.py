"""Offline comparison page, generated from validated window results."""
from html import escape
from pathlib import Path

from plan import SCENARIOS

LABEL = dict(zip(SCENARIOS, [
    "Demo · 节点查询", "节点点查", "边点查", "出边计数", "邻接 Top 20",
    "改节点属性", "改边属性", "MERGE 命中", "新增节点", "新增边", "MERGE 新建",
    "物理删边", "删除孤立节点", "同源新增边", "混合读写"
]))

HEAD = """<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>pgadj × Neo4j | mgbench</title>
<style>
*{box-sizing:border-box}body{font:15px/1.55 system-ui,"Microsoft Yahei",sans-serif;color:#152d44;background:#f3f6f8;
margin:0;padding:26px 4vw 48px;font-variant-numeric:tabular-nums}
main{max-width:1130px;margin:auto}h1{font-size:34px;letter-spacing:-.7px;margin:8px 0 14px}small,p,footer{color:#4a6072}
small{letter-spacing:2px;font-size:12px;font-weight:650}p{margin:6px 0 16px}
section{background:white;border:1px solid #d6e1e7;border-radius:12px;margin:16px 0;overflow:auto}
table{width:100%;border-collapse:collapse;white-space:nowrap;font-size:14px}
th,td{text-align:right;padding:10px 14px;border-bottom:1px solid #e4ebf0}
th{font-weight:600;background:#eef3f6}th:first-child,td:first-child{text-align:left}
tr:hover{background:#f5f9fb}b{font-weight:650}code{color:#6a7c8c;font-size:11px;padding-left:8px}
.pg{color:#007264}.neo{color:#335ebd}.chart{min-width:110px;width:18%}
i{display:block;height:7px;border-radius:2px;background:#078577;margin:3px 0}
i+i{background:#5079ce}label{display:inline-block;padding:4px 13px;border:1px solid #ccd8e2;border-radius:6px;
cursor:pointer;margin:3px;background:white}
input{position:absolute;opacity:0}input:focus-visible+label{outline:2px solid #5079ce}
input:checked+label{background:#17364e;color:white;border-color:#17364e}

footer{font-size:13px}summary{cursor:pointer;font-weight:600}details{margin:18px 0}
@media print{body{padding:0;background:white}section{overflow:visible}table{font-size:11px}
th,td{padding:5px}label,input{display:none}tr{break-inside:avoid}}
</style><main><small>MGBENCH &nbsp; / &nbsp; CYPHER</small>
<h1>pgadj 与 Neo4j 性能对比</h1>"""


def page(summary, detailed, verified):
    smoke = Path('mode').read_text().strip() == 'smoke'
    title = "冒烟测试 · 仅验证功能" if smoke else "双轮交叉对照"
    operations = sum(d["count"] for d in detailed)
    retries = sum(d["retries"] for d in detailed)
    workers = list(dict.fromkeys(r['workers'] for r in summary))
    styles = ''.join(f'#w{w}:checked~section tbody tr:not(.w{w}),#w{w}:checked~details tr[data-run]:not(.w{w}){{display:none}}'
                     for w in workers)
    parts = [HEAD.replace('</style>',styles+'</style>'),
             f'<p>{title}　·　{operations:,} 次计时请求　·　{retries} 次重试　·　校验通过</p>']
    graph = next((r for r in summary if r['scenario'] != 'demo'),None)
    if graph:
        parts.append(f"""<p>CRUD 图 · {escape(graph['distribution'])} · 初始 {graph['vertices']:,} 节点 / {graph['edges']:,} 边
                      · 终态 {verified['nodes']:,} 节点 / {verified['edges']:,} 边 · 双向邻接校验通过</p>""")
    if any(r['scenario']=='demo' for r in summary):
        parts.append('<p>Demo 使用独立的固定图，包含 20,000 个节点和 50,000 条边。</p>')
    if len(workers)>1:
        for k, label in [('all','全部')] + [(f'w{w}', f'{w} 并发') for w in workers]:
            checked = 'checked' if k == 'all' else ''
            parts.append(f'<input id="{k}" type="radio" name="concurrency" {checked}><label for="{k}">{label}</label>')
    parts.append("""<section><table><thead><tr><th>场景</th><th>并发</th>
    <th class="pg">pgadj TPS</th><th class="neo">Neo4j TPS</th><th>行内吞吐对比</th><th>TPS 比值</th>
    <th class="pg">pgadj P99 / ms</th><th class="neo">Neo4j P99 / ms</th></tr></thead><tbody>""")
    for r in summary:
        op, w = r["scenario"], r["workers"]
        a, b = r["pgadj_ops_s"], r["neo4j_ops_s"]
        parts.append(f"""<tr class=w{w}><td>{LABEL[op]}<code>{op}</code></td>
            <td>{w}</td><td class=pg>{a:,.1f}</td><td class=neo>{b:,.1f}</td>
            <td class=chart><i style="width:{100*a/max(a,b):.2f}%"></i><i style="width:{100*b/max(a,b):.2f}%"></i></td>
            <td><b>{a/b:.2f}×</b></td><td>{r['pgadj_p99_ms']:.3f}</td><td>{r['neo4j_p99_ms']:.3f}</td></tr>""")
    parts.append("""</tbody></table></section>
        <p>比值为 pgadj TPS ÷ Neo4j TPS。每行上方绿色代表 pgadj，下方蓝色代表 Neo4j。条长按本行较大的 TPS 归一化。P99 越低越好。</p>
        <details><summary>逐轮数据与执行顺序</summary><section><table>
        <tr><th>场景</th><th>并发</th><th>轮次</th><th>数据库</th><th>请求数</th><th>TPS</th>
        <th>P50 / ms</th><th>P95 / ms</th><th>P99 / ms</th><th>重试</th></tr>""")
    for r in detailed:
        parts.append(f"""<tr data-run class=w{r['workers']}><td>{LABEL[r['scenario']]}</td><td>{r['workers']}</td><td>{r['repeat']}</td>
          <td>{escape(r['vendor'])}</td><td>{r['count']}</td><td>{r['ops_s']:,.1f}</td>
          <td>{r['p50_ms']:.3f}</td><td>{r['p95_ms']:.3f}</td><td>{r['p99_ms']:.3f}</td><td>{r['retries']}</td></tr>""")
    parts.append(f"""</table></section></details><footer>
        使用 mgbench 的 Python 客户端。每个请求为一次自动提交，TPS 取成功请求总数除以总计时秒数。分位数取各轮分位数的算术平均。<br>
        计时含驱动、传输、结果消费、断言和重试。Demo 使用上游查询，其余为 pgadj 自定义负载。短时本机对比仅适用于当前环境和数据分布。
        </footer></main></html>""")
    Path('comparison.html').write_text(''.join(parts),encoding='utf-8')
