from pathlib import Path
import csv, json, re, subprocess,sys,shutil,html
out=Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True,parents=True)
name='pgadj-G5-tid'
src=Path('../../docs/G5-tid.md')
shutil.copyfile(src,out/(name+'.md'))
for f in ['inputs','topology','summary']:
    shutil.copyfile('results/'+f+'.csv',out/(name+'-'+f+'.csv'))
s=subprocess.check_output(['pandoc',str(src),'-f','gfm','-t','html5','--no-highlight','--wrap=none']).decode()
s=re.sub('<colgroup>.*?</colgroup>','',s,flags=re.S)
s=s.replace('<table>',"<div class='scroll'><table>").replace('</table>',"</table></div>")
z=json.load(open('results/analysis.json'))
v=z['arms']; legs=z['projection'][1:]
labels=['VID 主键','直接 TID','批量 TID']
bars=''
for item,label in zip(legs,labels):
    w=item['delta_ms']/legs[0]['delta_ms']*100
    bars+=f"""<div class="row"><span>{label}</span><div class="track"><div class="bar" style="width:{w:.3f}%"></div></div><b>{item['delta_ms']:.3f}</b></div>"""
panel=f'''<figure><figcaption>额外读取姓名的耗时 <small>同轮热测 · ms</small></figcaption>{bars}</figure>'''
s=s.replace('<h2',panel+'<h2',1)
inp='<h2>16 个起点逐项对照</h2><p>每个起点分别取 32 轮中位数。前三列增量均扣除相同起点的 G5 纯遍历耗时。末列是批量模式下的页组数，不含逐行处理的顶点。</p><div class="scroll"><table><thead><tr><th>起点 Person.id</th><th>人数</th><th>VID 增量 ms</th><th>直接增量 ms</th><th>批量增量 ms</th><th>页组</th></tr></thead><tbody>'
for x in csv.DictReader(open('results/inputs.csv')):
    inp+='<tr><td>'+x['personId']+'</td><td>'+x['vertices']+'</td>'+''.join(f'<td>{float(x[k]):.3f}</td>' for k in ['pk_delta','direct_delta','batch_delta'])+'<td>'+x['groups']+'</td></tr>'
inp+='</tbody></table></div>'
s+=inp
s+='<h2>实际计时 SQL</h2>'
for k,q in json.load(open('results/times.json'))['meta']['queries'].items():
    s+=f'<details><summary>{k}</summary><pre>{html.escape(q)}</pre></details>'
page='''<!DOCTYPE html><html lang="zh-CN"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>pgadj G5 · 顶点姓名回表测试</title>
<style>
*{box-sizing:border-box}body{margin:0;font:16px/1.78 system-ui,sans-serif;color:#172e40;background:#f4f6f7}main{margin:auto;max-width:1000px;padding:40px 56px 72px;background:#fff;border-top:5px solid #08786c}nav{display:flex;gap:9px;flex-wrap:wrap}nav a{font-size:14px;text-decoration:none;border:1px solid #c1d4d9;padding:4px 12px;border-radius:5px;color:#175452}nav a:hover{background:#eaf6f4}header{font:600 13px system-ui;letter-spacing:.14em;color:#08786c;margin:28px 0 5px}h1{font-size:clamp(23px,3.3vw,33px);margin:10px 0;line-height:1.43}h2{font-size:22px;margin:36px 0 12px;padding-top:16px;border-top:1px solid #d8e1e5}h3{font-size:18px}strong{color:#07685c}small{font-weight:400;color:#516473}p,li{overflow-wrap:anywhere}li{margin:10px 0}ul,ol{padding-left:24px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums;white-space:nowrap}td,th{text-align:right;padding:8px 10px;border-bottom:1px solid #dde5e8}td:first-child,th:first-child{text-align:left}th{background:#17384a;color:#fff}tr:nth-child(even){background:#f1f7f8}tr:hover{background:#e5f6ef}pre{padding:18px;overflow:auto;color:#dcf3ed;background:#152f40;border-radius:5px;font:14px/1.55 monospace;white-space:pre-wrap;overflow-wrap:anywhere}summary{cursor:pointer;color:#006c60}figure{font-variant-numeric:tabular-nums;margin:26px 0 0;background:#f4f8f9;padding:18px 22px;border-radius:8px}figcaption{display:flex;justify-content:space-between;font-weight:650;margin-bottom:12px}.row{display:grid;grid-template-columns:88px 1fr 56px;align-items:center;gap:12px;font-size:15px;line-height:2.3}.row b{text-align:right}.track{background:#e2eaed}.bar{background:#66808d;height:14px}.row:nth-child(3) .bar{background:#25829a}.row:nth-child(4) .bar{background:#058372}@media(max-width:680px){main{padding:20px 15px}figure{padding:14px}.row{grid-template-columns:70px 1fr 45px;gap:8px;font-size:14px}nav a{padding:4px 7px}h2{font-size:19px}}@media print{nav{display:none}main{padding:0}.scroll{overflow:visible}table{font-size:11px}figure,tr{break-inside:avoid}}
</style><main><nav>'''
for suffix,title in [('.zip','源码和原始记录'),('-inputs.csv','16 个起点 CSV'),('-topology.csv','纯遍历 CSV'),('.md','Markdown')]:
    page+=f'<a href="{name+suffix}" download>{title}</a>'
page+='<a href="#cases">逐起点结果 ↓</a></nav><header>POSTGRESQL 18　 /　 LDBC SF1　 /　 HOT CACHE</header>'
page+=s.replace('<h2>16 个起点','<h2 id="cases">16 个起点')+'</main></html>'
(out/(name+'.html')).write_text(page)
