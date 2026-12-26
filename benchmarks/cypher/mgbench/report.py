"""Reject incomplete/invalid results before emitting paired comparisons."""
import csv
import hashlib
import json
import math
from pathlib import Path
from statistics import mean

from plan import Plan, windows, path_for, entry, VENDORS


def verified_pairs():
    mode = Path("mode").read_text().strip()
    if mode not in ('smoke','compare'):
        raise ValueError(mode)
    digest = hashlib.sha256()
    rows = []
    names = Path("scenarios").read_text().split() if Path("scenarios").exists() else ()
    plan = Plan.load() if Path("plan.json").exists() else None
    if plan:
        if mode != plan.mode or tuple(names) != plan.names:
            raise ValueError('Run plan and scenario manifest disagree')
        digest.update(plan.dump().encode())
    schedule = plan.windows() if plan else windows(mode, names)
    for row in schedule:
        pair = {}
        for v in VENDORS:
            path = path_for(row,v)
            data = path.read_bytes()
            digest.update(data)
            doc = json.loads(data)
            cfg = doc["__run_configuration__"]
            if plan and cfg["paired"]["plan"] != plan.fingerprint():
                raise ValueError(f"Run plan mismatch {path}")
            s = entry(doc, row) if names else entry(doc)
            lat = s["latency_stats"]
            n = row["count"]
            samples = [lat[k] for k in ('min','p50','p75','p90','p95','p99','max')]
            if not (cfg['vendor']==v and cfg['paired']['slot']==str(row['slot']) and
                    s['num_workers']==row['workers']==len(s['completed_per_worker']) and
                    min(s['completed_per_worker'])>0 and
                    sum(s['completed_per_worker'])==s['count']==s['queries_executed']==lat['iterations']==n and
                    s['warmup']==row['warm'] and sum(s["operations"].values())==n and
                    sum(s["total_operations"].values())==n+row["warm"] and
                    all(math.isfinite(x) and x>0 for x in samples) and samples==sorted(samples) and
                    samples[0]<=lat['mean']<=samples[-1] and
                    s['duration']>0 and math.isclose(s['throughput'],n/s['duration']) and
                    len(s['input_sha256'])==64 and s['retries']>=0):
                raise ValueError(f'Invalid measurements {path}')
            wanted = {"hot":"EC"}.get(row['op'], row['op'])
            # Early runs counted both identical MERGE templates as the same query.
            # Their distinct pools are verified independently during graph replay.
            if not plan and wanted in ('EM0','EM1') and set(s['operations']) <= {'EM0','EM1'}:
                wanted = next(iter(s['operations']))
            if wanted != 'mix' and s['operations']!={wanted:n}:
                raise ValueError(f'Unexpected query {path} {s["operations"]}')
            pair[v]=s
        for key in ('input_sha256','operations','total_operations'):
            if pair['pgadj'][key]!=pair['neo4j'][key]:
                raise ValueError(f'Input mismatch {path} {key}')
        rows.append((row,pair))
    return rows, digest.hexdigest()


def write_csv(file, rows):
    with open(file,'w',newline='') as f:
        wr=csv.DictWriter(f,fieldnames=list(rows[0]))
        wr.writeheader()
        wr.writerows(rows)


def report():
    pairs,digest = verified_pairs()
    check = json.loads(Path("verified.json").read_text())
    if check['status'] != 'PASS' or check['digest'] != digest:
        raise ValueError('Verification missing or data changed')
    plan = Plan.load() if Path("plan.json").exists() else None

    def fixture(op):
        if op == "demo":
            return dict(vertices=20000, edges=50000, distribution="demo", seed=2026)
        if not plan:
            return dict(vertices=100000, edges=1000000, distribution="legacy", seed="")
        return dict(vertices=plan.vertices, edges=plan.edges, distribution=plan.distribution, seed=plan.seed)

    detailed,summary=[],[]
    by_case={}
    for row,pair in pairs:
        op,w=row['op'],row['workers']
        by_case.setdefault((op,w),[]).append(pair)
        for vendor in row["order"]:
            s=pair[vendor]
            detailed.append(dict(scenario=op,workers=w,repeat=row['rep']+1,vendor=vendor,count=s['count'],
                                 **fixture(op), warmup=s['warmup'], read_samples=s.get('read_samples',0),
                                 unique_sources=s.get('unique_sources',0),
                                 busiest_source_count=s.get('busiest_source_count',0),
                                 seconds=s['duration'],ops_s=s['throughput'],retries=s['retries'],
                                 **{k+'_ms':s['latency_stats'][k]*1000 for k in ('mean','p50','p95','p99','max')},
                                 input_sha256=s['input_sha256']))
    for (op,w),runs in by_case.items():
        r=dict(scenario=op,workers=w,rounds=len(runs),**fixture(op))
        qps={}
        for v in VENDORS:
            qps[v]=sum(s[v]['count'] for s in runs)/sum(s[v]['duration'] for s in runs)
            r[v+'_ops_s']=round(qps[v],2)
            for k in ('mean','p50','p95','p99'):
                r[v+'_'+k+'_ms']=round(mean(s[v]['latency_stats'][k] for s in runs)*1000,4)
            r[v+'_retries']=sum(s[v]['retries'] for s in runs)
        r['pgadj_vs_neo4j']=round(qps['pgadj']/qps['neo4j'],3)
        summary.append(r)
    write_csv('windows.csv',detailed)
    write_csv('comparison.csv',summary)
    from dashboard import page
    page(summary,detailed,check)
    print("Latency in ms. Ratio = pgadj TPS / Neo4j TPS")
    print("case   jobs |  pgadj TPS     p95     p99 |  Neo4j TPS     p95     p99 |  ratio")
    for row in summary:
        metrics = " | ".join(f"{row[v+'_ops_s']:10.1f} {row[v+'_p95_ms']:7.2f} {row[v+'_p99_ms']:7.2f}"
                             for v in VENDORS)
        print(f"{row['scenario']:<6} {row['workers']:4} | {metrics} | {row['pgadj_vs_neo4j']:6.2f}")
    print(f"PASS {len(detailed)} measurements, {sum(r['count'] for r in detailed)} measured operations")


if __name__=="__main__":
    report()
