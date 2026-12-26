import csv,math,statistics,itertools
from pathlib import Path
from statistics import median
def read(path):
    with open(path) as f:
        return [r for r in csv.DictReader(f) if int(r['pair'])>=0]
def groups(kind,op,n,phase):
    suff={'JDBC':'','server':'-inside','server4':'-inside4'}[kind]
    path=Path(phase+suff+'.csv')
    if not path.exists():return []
    data=[x for x in read(path) if x['op']==op and str(x.get('n',n))==str(n)]
    collected=[]
    for k,window in itertools.groupby(data,lambda r:r['pair']):
        window=list(window)
        s1='b' if phase=='swap' else 'a'
        old=[r for r in window if r['store']==s1]
        new=[r for r in window if r['store']!=s1]
        expected=4 if kind=='server4' else 1
        if len(old)!=expected or len(new)!=expected:continue
        assert all(x['version']=='old' for x in old)
        assert all(x['version']==('new' if phase!='aa' else 'old') for x in new)
        assert len(set(r['requests'] for r in window))==1
        def summarize(group):
            if kind=='JDBC':
                return {f:float(group[0][f]) for f in ('tps','pg_exec_us','pg_cpu_us','p95_ms')}
            return {'wall_us':max(float(z['wall_us']) for z in group),
                    'cpu_us':statistics.mean(float(z['cpu_us']) for z in group)}
        collected.append((summarize(old),summarize(new),new[0].get('position',new[0].get('core',new[0].get('core_group')))))
    return collected
def quant(arr,p):
    s=sorted(arr)
    x=p*(len(s)-1);i=math.floor(x)
    return s[i]+(s[min(i+1,len(s)-1)]-s[i])*(x-i)
def build():
    rows=[]
    for kind,op,n in [('JDBC','ER',1),('JDBC','RL',4),('JDBC','ER',4),('JDBC','RL',1),('server','ER',1),('server','RL',1),('server4','RL',4)]:
        pools={p:groups(kind,op,n,p) for p in ('own','swap','aa')}
        pools['AB']=pools['own']+pools['swap']
        for phase,gs in pools.items():
            if not gs:continue
            for metric in gs[0][0]:
                a=[x[metric] for x,y,z in gs]; b=[y[metric] for x,y,z in gs]
                ratios=[100*(v/u-1) for u,v in zip(a,b)]
                N=len(a)
                # Distribution-free order statistic interval for the population median, assuming independent pairs.
                rank=max([k for k in range(1,N//2+1) if 2*sum(math.comb(N,j) for j in range(k))<=.05*2**N] or [1])
                rows.append(dict(method=kind,op=op,n=n,phase=phase,metric=metric,pairs=N,
                    median_a=round(median(a),3),median_b=round(median(b),3),paired_delta_pct=round(median(ratios),2),
                    q25=round(quant(ratios,.25),2),q75=round(quant(ratios,.75),2),
                    min=round(min(ratios),2),max=round(max(ratios),2),
                    neg_pairs=sum(x<0 for x in ratios),
                    median_low=round(sorted(ratios)[rank-1],2),median_high=round(sorted(ratios)[-rank],2),
                    **{f'order_{z}':round(median([d for (_,_,e),d in zip(gs,ratios) if e==z]),2) if any(e==z for _,_,e in gs) else '' for z in ('0','1')}))
    return rows
if __name__=='__main__':
    rows=build()
    with open('summary.csv','w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
    for x in rows:
        if x['phase'] in ('AB','aa') and x['metric'] not in ('p95_ms','pg_cpu_us','pg_exec_us'):
            print(' '.join(str(v) for v in x.values()))
