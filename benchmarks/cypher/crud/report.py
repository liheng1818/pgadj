#!/usr/bin/env python3
"""Validate all measured windows before emitting paired comparisons."""
import csv
from pathlib import Path
import re
import sys

OPS = dict(NC="新增节点", NR="节点点查", NU="更新节点", ND="删除孤立节点",
           EC="新增边", ER="端点查边", EU="更新边", ED="物理删边",
           RL="邻接 Top 20", RC="出边计数", EM0="MERGE 新增边", EM1="MERGE 更新边")
ENGINES = ("old","new","neo")

def require(test, msg):
    if not test:
        raise ValueError(msg)

def load(file, phases):
    rows = {}
    with open(file, newline="",encoding="utf-8") as f:
        for r in csv.DictReader(f):
            slot = int(r['slot'])
            phase = r['phase']
            n = int(r['clients'])
            require((slot,phase,n) in phases, str(r))
            key = (r['op'],r['engine'],slot)
            require(key not in rows, f"Duplicate {key}")
            counts = [int(c) for c in r['per_thread'].split('|')]
            require(int(r['errors'])==0 and len(counts)==n and min(counts)>0 and
                    sum(counts)==int(r['ops']),f"Failed or inactive worker {r}")
            require(float(r['seconds'])>0 and float(r['ops_s'])>0, str(r))
            latency = [float(r[x]) for x in ('p50_ms','p95_ms','p99_ms','max_ms')]
            require(latency == sorted(latency),str(r))
            rows[key] = r
    expected={(op,e,s) for op in OPS for e in ENGINES for s,_,_ in phases}
    require(set(rows)==expected,f"Missing or unknown windows {set(rows)^expected}")
    return rows

def main():
    load("probe.csv",[(4,"probe",1)])
    if "--preflight" in sys.argv:
        print("All 36 preflight probes passed")
        return
    raw = load("results.csv",[(0,"warm",1),(1,"score",1),(2,"warm",4),(3,"score",4)])
    score=[r for r in raw.values() if r['phase']=='score']
    checks=Path("verify.log").read_text()
    adjacency=Path("adjacency.log").read_text()
    audit=[]
    for e in ENGINES:
        match=re.search(rf'^VERIFY {e} nodes=(\d+) edges=(\d+) PASS$',checks,re.M)
        require(match, "Graph verification missing for "+e)
        audit.append(match[0])
        if e!='neo':
            for direction in ["OUT","IN"]:
                line=f"ADJ {e} {direction} edges={match[2]} PASS"
                require(line in adjacency.splitlines(),line+" missing")
                audit.append(line)
    total=sum(int(x['ops']) for x in score)
    retries=sum(int(x['retries']) for x in score)
    seconds=sum(float(x['seconds']) for x in raw.values())
    print(f"72 scored, {total} requests, {retries} retries, 0 errors, warm+score {seconds:.2f} s")
    report=['# pgadj 与 Neo4j 单项对比 · 1 和 4 并发','',
            '单轮短测，吞吐单位为每秒成功完成的逻辑请求，延迟单位为毫秒。每个请求对应一个自动提交事务。每组独立统计，未做稳态筛选。','',
            f'36 次预检和 72 个计时窗口均通过。计时期间完成 {total:,} 次请求，重试 {retries} 次，最终失败 0 次。预热加采样共 {seconds:.1f} 秒。建库和结果检查另计。','']
    data=[]
    for n,slot in [(1,1),(4,3)]:
        report += [f'## {n} 并发','',
             '|用例|原版 TPS|优化版 TPS|Neo4j TPS|优化版较原版|优化版 / Neo4j|原版 P95|优化版 P95|Neo4j P95|',
             '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
        for op,name in OPS.items():
            r=[raw[op,e,slot] for e in ENGINES]
            a,b,c=[float(x['ops_s']) for x in r]
            d=dict(op=op,name=name,clients=n)
            for metric in ('ops_s','p50_ms','p95_ms','p99_ms','max_ms','ops','seconds','retries','errors'):
                for x in r:
                    d[x['engine']+'_'+metric]=x[metric]
            d["new_vs_old_pct"]=round(100*(b/a-1),2)
            d["new_vs_neo_ratio"]=round(b/c,3)
            d["new_p95_vs_old_pct"]=round(100*(float(r[1]['p95_ms'])/float(r[0]['p95_ms'])-1),2)
            data.append(d)
            fields=[f'{op} {name}',f'{a:,.1f}',f'{b:,.1f}',f'{c:,.1f}',f'{100*(b/a-1):+.1f}%',f'{b/c:.2f}×']+[f"{float(x['p95_ms']):.3f}" for x in r]
            report.append('|'+'|'.join(fields)+'|')
            print(n,op,round(a,1),round(b,1),round(c,1),round(d["new_vs_old_pct"],1),d['new_vs_neo_ratio'],'P95',*[x['p95_ms'] for x in r])
        report.append('')
    report+=['## 核验','','核验包括预检、预热和正式采样产生的变更。各系统在相同时长内完成的写入次数不同，因此最终图大小也不同。','','```text',*audit,'```','',
             '原始样本数和分位数见 results.csv。短时测量可能受 JVM 编译、缓存状态、调度或检查点影响。只对同一操作和并发档进行比较。']
    Path('REPORT.md').write_text('\n'.join(report)+'\n',encoding='utf-8')
    with open('pgadj-crud-comparison.csv','w',newline='',encoding='utf-8-sig') as f:
        out=csv.DictWriter(f,fieldnames=list(data[0]))
        out.writeheader()
        out.writerows(data)

if __name__=="__main__":
    main()
