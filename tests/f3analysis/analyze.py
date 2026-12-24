"""Audit raw samples. All arm comparisons are ratios of sums of per-case medians."""
import csv,json,hashlib,sys
from pathlib import Path
import numpy as np
def read(k):return json.loads(Path('results',k+'.json').read_text())
def emit(name,rows):
    with open('results/'+name+'.csv','w',encoding='utf-8-sig') as f:
        out=csv.DictWriter(f,fieldnames=list(rows[0]));out.writeheader();out.writerows(rows)
work=read('work'); assert len(work)==25
def f(x):return round(float(x),6)
def joined(m):
    pg,check=read('pg'+str(m)),read('pgcheck'+str(m))
    assert check['begin']['cpu.max']=='200000 100000' and check['begin']['memory.max']=='8589934592'
    assert check['affinity']==[0,1] and check['mixed']==m
    for k in ['checks','hash','settings','store_bytes']:assert pg['config'][k]==check['config'][k],k
    assert [r['phase'] for r in check['rounds']]==['warm']*18+['confirm']*32
    assert [r['phase'] for r in pg['rounds']]==['warm']*18+['main']*16
    pg['rounds']+=check['rounds'][18:]
    return pg
def main(graphs):
    samples=[];totals=[];cases=[];health=[]
    for m in graphs:
        graph=('KNOWS','MIXED')[m]
        neo,pg=read('neo'+str(m)),joined(m)
        for inst in (neo,pg):
            assert inst['begin']['cpu.max']=='200000 100000' and inst['begin']['memory.max']=='8589934592'
            assert inst['affinity']==[0,1] and inst['mixed']==m
            assert all(len(b['rows'])==25 for b in inst['rounds'])
        assert neo['config']['store']=='block-block-1.1'
        assert dict(neo['config']['server'])['server.memory.pagecache.size']=='128.00MiB'
        assert [b['warm'] for b in neo['rounds']]==[True]*18+[False]*16
        assert neo['config']['checks']==[[x['endpoints'],x['answer']] for x in work]
        settings=pg['config']['settings']
        assert settings['pgadj.enable_vm']==settings['pgadj_before.enable_vm']=='on' and settings['shared_buffers']=='16384'
        assert [b['phase'] for b in pg['rounds']]==['warm']*18+['main']*16+['confirm']*32
        for x,p in zip(work,pg['config']['checks'],strict=True):
            assert p['before']==p['f3']
            for a in ['loop','e2e']:
                assert p['before'][a]['checksum']==x['answer']
                st=p['f3'][a]['stats']
                assert not st['result_spilled'] and st['vertex_heap']==st['edge_heap']==0
                assert st['vertex_vm']==x['reached']+1 and st['edge_vm']==x['examined']
                assert st['cursor_bytes']==15376
        for a,b in zip(neo['rounds'],pg['rounds'][:34],strict=True):
            assert [z['i'] for z in a['rows']]==[z['i'] for z in b['rows']]
        for ispg,obj in [(False,neo),(True,pg)]:
            for r in obj['rounds']:
                phase=r.get('phase') or ('warm' if r['warm'] else 'main')
                for order,z in enumerate(r['rows']):
                    i=z['i'];x=work[i]
                    for arm in (k for k in z if k!='i'):
                        entries=z[arm] if ispg else {'neo':z[arm]}
                        for j,(label,t) in enumerate(entries.items()):
                            samples.append(dict(graph=graph,phase=phase,rep=r['rep']+1,seq=order+1,query=x['query'],case=x['case'],root=x['original'],arm=arm,engine=label,within_pair=j+1 if ispg else '',ns=t['ns'],cpu_ns=t.get('cpu_ns',''),reads=t.get('reads','')))
        def matrix(label,arm,phase):
            obj=neo if label=='neo' else pg
            rr=[]
            for r in obj['rounds']:
                if (r.get('phase') or ('warm' if r.get('warm') else 'main'))!=phase:continue
                v=[]
                for z in sorted(r['rows'],key=lambda z:z['i']):
                    rec=z['loop' if arm=='cpu' else arm]
                    if label!='neo':rec=rec[label]
                    v.append(rec['cpu_ns' if arm=='cpu' else 'ns']/1e6)
                rr.append(v)
            out=np.array(rr)
            assert np.all(out>0)
            return out
        for phase,arm in [('main','loop'),('main','e2e'),('main','cpu'),('confirm','loop'),('confirm','cpu')]:
            hasneo=phase=='main' and arm!='cpu'
            labels=['before','f3']+(['neo'] if hasneo else [])
            mats={t:matrix(t,arm,phase) for t in labels}
            mds={t:np.median(v,axis=0) for t,v in mats.items()}
            first=np.array([[next(iter(z['loop' if arm=='cpu' else arm]))=='before' for z in sorted(rr['rows'],key=lambda z:z['i'])] for rr in pg['rounds'] if rr['phase']==phase])
            n=len(first)
            assert (first.sum(0)==n//2).all() and n==(16 if phase=='main' else 32)
            rng=np.random.default_rng(500+m)
            # Resample whole rounds; keep both PG versions in each pair.
            idx=rng.integers(n,size=(4000,n))
            boot={t:np.median(v[idx if t!='neo' else rng.integers(n,size=(4000,n))],axis=1) for t,v in mats.items()}
            for t,arr in mats.items():
                v=arr.sum(axis=1)
                health.append(dict(graph=graph,phase=phase,arm=arm,engine=t,rounds=n,first_half=f(np.median(v[:n//2])),last_half=f(np.median(v[n//2:])),median=f(np.median(v)),mean=f(np.mean(v)),min=f(np.min(v)),max=f(np.max(v))))
            for i,x in enumerate(work):
                d=dict(graph=graph,phase=phase,arm=arm,query=x['query'],case=x['case'],root=x['original'],expanded=x['expanded'],examined=x['examined'])
                for t in ['before','f3','neo']:
                    for q in [25,50,75]:
                        d[f'{t}_p{q}_ms']=f(np.percentile(mats[t][:,i],q)) if t in mats else ''
                d['reduction_pct']=f(100*(1-mds['f3'][i]/mds['before'][i]))
                cases.append(d)
            for k in range(6):
                s=slice(5*k,5*k+5) if k<5 else slice(None)
                q='G'+str(k+1) if k<5 else 'total'
                factor=.2 if k<5 else 1
                val={t:v[s].sum()*factor for t,v in mds.items()}
                rnd={t:v[:,s].sum(1) for t,v in mats.items()}
                bs={t:v[:,s].sum(1) for t,v in boot.items()}
                lo,hi=np.quantile(100*(1-bs['f3']/bs['before']),[.025,.975])
                diff=100*(1-val['f3']/val['before'])
                baseline,f3=val['before'],val['f3']
                gap=f(100*(f3/val['neo']-1)) if hasneo else ''
                ci=np.percentile(100*(bs['f3']/bs['neo']-1),[2.5,97.5]) if hasneo else None
                def groupby_order(mask):
                    return f(100*(1-mats['f3'][:,s][mask[:,s]].sum()/mats['before'][:,s][mask[:,s]].sum()))
                row=dict(graph=graph,phase=phase,arm=arm,query=q,before_ms=f(baseline),f3_ms=f(f3),reduction_pct=f(diff),lo95=f(lo),hi95=f(hi),neo_ms=f(val['neo']) if hasneo else '',f3_vs_neo_pct=gap,gap_lo95=f(ci[0]) if hasneo else '',gap_hi95=f(ci[1]) if hasneo else '',wins_inputs=int((mds['f3'][s]<mds['before'][s]).sum()),wins_rounds=int((rnd['f3']<rnd['before']).sum()),n=n,round_median_reduction_pct=f(100*(1-np.median(rnd['f3'])/np.median(rnd['before']))),round_mean_reduction_pct=f(100*(1-rnd['f3'].mean()/rnd['before'].mean())),before_first_mean_reduction_pct=groupby_order(first),f3_first_mean_reduction_pct=groupby_order(~first))
                totals.append(row)
                print(m,phase,arm,q,*[round(v,3) for v in [baseline,f3,diff,lo,hi]],f(gap) if hasneo else '-',str(row['wins_rounds'])+'/'+str(n))
    for name,rows in [('samples',samples),('inputs',cases),('summary',totals),('rounds',health)]:emit(name,rows)
    Path('results/analysis.json').write_text(json.dumps(dict(summary=totals,rounds=health),indent=1))
if __name__=='__main__':main([int(a) for a in sys.argv[1:]] or [0,1])
