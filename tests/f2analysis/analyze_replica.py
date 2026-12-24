"""Report the second set of 32 rounds separately from the primary comparison."""
from analyze import read,work,f,emit
from pathlib import Path
import numpy as np,json
samples=[];rows=[]
for m,g in enumerate(('KNOWS','MIXED')):
    neo=read('replica'+str(m));pg=read('pg'+str(m))
    assert neo['begin']['cpu.max']=='200000 100000' and neo['begin']['memory.max']=='8589934592'
    assert neo['affinity']==[0,1] and neo['mixed']==m
    assert neo['config']['store']=='block-block-1.1'
    assert dict(neo['config']['server'])['server.memory.pagecache.size']=='128.00MiB'
    assert [z['phase'] for z in neo['rounds']]==['warm']*18+['confirm']*32
    assert neo['config']['checks']==[[x['endpoints'],x['answer']] for x in work]
    for r in neo['rounds']:
        for i,z in enumerate(r['rows']):
            x=work[z['i']]
            assert r['phase']=='warm' or z['loop']['reads']==0
            samples.append(dict(graph=g,phase=r['phase'],rep=r['rep']+1,seq=i+1,query=x['query'],case=x['case'],ns=z['loop']['ns'],reads=z['loop']['reads']))
    def mm(db,t):
        out=[]
        for r in db['rounds']:
            if r['phase']!='confirm':continue
            out.append([(z['loop'] if t=='neo' else z['loop'][t])['ns']/1e6 for z in sorted(r['rows'],key=lambda a:a['i'])])
        return np.array(out)
    for a,b in zip(neo['rounds'][18:],pg['rounds'][34:],strict=True):
        assert [t['i'] for t in a['rows']]==[t['i'] for t in b['rows']]
    old,x,y=mm(pg,'before'),mm(pg,'f2'),mm(neo,'neo')
    rng=np.random.default_rng(943+m)
    a,b=[np.median(d[rng.integers(32,size=(4000,32))],axis=1) for d in (x,y)]
    for k in range(6):
        sl=slice(k*5,k*5+5) if k<5 else slice(None)
        v1,v2,v3=[np.median(z[:,sl],axis=0).sum()*(0.2 if k<5 else 1) for z in (old,x,y)]
        lo,hi=np.percentile(100*(a[:,sl].sum(1)/b[:,sl].sum(1)-1),[2.5,97.5])
        d=dict(graph=g,query='G'+str(k+1) if k<5 else 'total',before_ms=f(v1),f2_ms=f(v2),neo_ms=f(v3),f2_vs_neo_pct=f(100*(v2/v3-1)),gap_lo95=f(lo),gap_hi95=f(hi))
        print(d);rows.append(d)
emit('replica',rows);emit('replica-samples',samples)
Path('results/replica.json').write_text(json.dumps(rows,indent=1))
