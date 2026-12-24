"""Thresholds apply to the per-query mean of the five input medians."""
from analyze import read, emit, f, joined, work
import statistics,json
from pathlib import Path
import numpy as np
out=[];seeds=[]
for m,g in enumerate(['KNOWS','MIXED']):
    pack=joined(m)
    for phase in ('main','confirm'):
        neo=read(('neo' if phase=='main' else 'replica')+str(m))
        rounds=16 if phase=='main' else 32
        pg=[r for r in pack['rounds'] if r['phase']==phase]
        ne=neo['rounds'][18:]
        assert len(ne)==len(pg)==rounds
        def samples(engine):
            a=[]
            for r in ne if engine=='neo' else pg:
                rows=sorted(r['rows'],key=lambda z:z['i'])
                assert [x['i'] for x in rows]==list(range(25))
                data=[z['loop'] if engine=='neo' else z['loop'][engine] for z in rows]
                assert all(x['reads']==0 and x['ns']>0 for x in data)
                a.append([x['ns']/1e6 for x in data])
            return np.asarray(a)
        old,x,y=map(samples,('before','f3','neo'))
        rng=np.random.default_rng(508+m+rounds)
        bx,by=[rng.integers(rounds,size=(20000,rounds)) for _ in range(2)]
        for k in range(5):
            q='G'+str(k+1);s=slice(5*k,5*k+5)
            a,b,c=[np.median(z[:,s],axis=0) for z in (old,x,y)]
            limit=20 if k==1 else 0 if m==1 and k>=2 else None
            for i in range(5):
                seeds.append(dict(graph=g,phase=phase,query=q,root=work[5*k+i]['original'],f2_ms=f(a[i]),f3_ms=f(b[i]),neo_ms=f(c[i]),gap_pct=f(100*(b[i]/c[i]-1))))
            if limit is None:continue
            xs,ys=x[:,s],y[:,s]
            boot=100*(np.median(xs[bx],axis=1).sum(1)/np.median(ys[by],axis=1).sum(1)-1)
            # 10 one-sided bounds, Bonferroni family alpha=0.05.
            hi=np.percentile(boot,99.5)
            half=[]
            for sl in (slice(None,rounds//2),slice(rounds//2,None)):
                half.append(f(100*(np.median(xs[sl],axis=0).sum()/np.median(ys[sl],axis=0).sum()-1)))
            d=dict(graph=g,phase=phase,query=q,target_pct=limit,f2_ms=f(a.mean()),f3_ms=f(b.mean()),neo_ms=f(c.mean()),gap_pct=f(100*(b.sum()/c.sum()-1)),upper995_pct=f(hi),
                   first_half_pct=half[0],last_half_pct=half[1],roots_within=int((b<c*(1+limit/100)).sum()),
                   passed=bool(hi<limit and b.sum()<c.sum()*(1+limit/100) and max(half)<limit))
            print(d);out.append(d)
assert len(out)==10
emit('goals',out);emit('seeds',seeds)
Path('results/goals.json').write_text(json.dumps(out,indent=1))
pilot=[]
for i in [1,2,3]:
    raw=read(f'pilot{i}')
    assert len(raw)==240
    for j in (5,10,15,20):
        vals=[statistics.mean(statistics.median(row[tag] for row in raw if row['i']==k) for k in range(j,j+5))/1e6 for tag in ['before','f3']]
        pilot.append(dict(stage=i,query=work[j]['query'],f2_ms=f(vals[0]),candidate_ms=f(vals[1]),reduction_pct=f(100*(1-vals[1]/vals[0]))))
emit('pilots',pilot)
