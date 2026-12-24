import json, numpy as np
from analyze import emit,f,read,work
details=[];summary=[]
for m in [0,1]:
    obj=read(f'focus{m}')
    g=['KNOWS','MIXED'][m]
    assert obj['config']['checks']==read(f'pg{m}')['config']['checks']
    assert [b['warm'] for b in obj['rounds']]==[True]*18+[False]*128
    for r in obj['rounds']:
        assert sorted(a['i'] for a in r['rows'])==list(range(5,10))
        for a in r['rows']:
            for j,(t,u) in enumerate(a['loop'].items()):
                assert r['warm'] or u['reads']==0
                details.append(dict(graph=g,phase='warm' if r['warm'] else 'isolated',rep=r['rep']+1,root=work[a['i']]['original'],case=a['i']-4,arm=t,order=j+1,ns=u['ns'],cpu_ns=u['cpu_ns'],reads=u['reads']))
    rr=[sorted(r['rows'],key=lambda z:z['i']) for r in obj['rounds'] if not r['warm']]
    first=np.array([[next(iter(x['loop']))=='before' for x in row]for row in rr])
    assert (first.sum(0)==64).all()
    for kind in ('ns','cpu_ns'):
        v,b=[np.array([[a['loop'][t][kind]/1e6 for a in row] for row in rr]) for t in ['before','f3']]
        idx=np.random.default_rng(421+m).integers(128,size=(4000,128))
        def value(z):return np.median(z,axis=-2).mean(axis=-1)
        diff=100*(1-value(b[idx])/value(v[idx]))
        lo,hi=np.quantile(diff,[.025,.975])
        z=dict(graph=g,arm=kind,before=f(value(v)),f3=f(value(b)),reduction_pct=f(100*(1-value(b)/value(v))),lo95=f(lo),hi95=f(hi),rounds_won=int((b.sum(axis=1)<v.sum(axis=1)).sum()),before_first_pct=f(100*(1-b[first].sum()/v[first].sum())),f3_first_pct=f(100*(1-b[~first].sum()/v[~first].sum())))
        print(z);summary.append(z)
emit('focus',summary)
emit('focus-samples',details)
open('results/focus.json','w').write(json.dumps(summary,indent=1))
